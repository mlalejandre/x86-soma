# Parche 1276: Las teclas F1 a F12 son del emulador cuando está delante

<!-- SOMA_1276_TECLAS_F -->

Va encima del 1275. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

En los ThinkPad, F1 a F12 salen de fábrica como silencio, volumen, micrófono, brillo... SOMA las atendía siempre, así que con SOMA PC delante F1 quitaba el sonido en vez de llegar al programa. Había más teclas que SOMA se quedaba:

- Alt+F4 cerraba la ventana de SOMA PC en vez de la de Windows.
- Alt abría el panel de SOMA o el dictado en vez del menú del programa.
- Control+punto abría los emoticonos.

## Qué cambia

Con un ordenador emulado encendido y delante, esas teclas son suyas. Vale para SOMA PC, SOMA MAC, Apple, Lisa y las consolas que son ordenadores con teclado (MSX, Commodore 64...).

- **En el ThinkPad**, SOMA pone el «bloqueo Fn» del portátil mientras el emulador está delante y lo deja como estaba al cambiar de ventana, apagar o reiniciar. Es el mismo que se pone a mano con Fn+Esc.
- **Fn+F1, F2, F3...** siguen siendo el silencio, el volumen y el brillo, también dentro del emulador.
- **Si el portátil no deja ponerlo**, SOMA traduce las teclas: el volumen y el silencio llegan como F1, F2 y F3, y las de F4 a F9 según avisa el teclado.
- **Siguen siendo de SOMA** la tecla Windows, Alt+Tab e Imprimir pantalla, para poder salir.
- En las consolas de mando (Mega Drive, SNES...) las teclas de volumen siguen como estaban.

La orden `brillo` dice cuál de las dos maneras usa el equipo («F1-F12 en los emuladores»).

## Cómo está hecho

- `acpi_teclas_f` y `fnlock_mira` (`src/arch/x86_64/acpi_sys.c`): `GMKS` y `SMKS` del dispositivo HKEY, desde el hilo del ACPI.
- `teclas_f_emula` (`src/arch/x86_64/backlight.c`): la traducción.
- `gui_emulador_delante` (`src/ui/gui.c`).

## Comprobado

- `tests/prueba_teclas_f_1276.py`: en QEMU, con dos ThinkPad de mentira (`tests/asm/hkey_1276.asl`), uno que deja poner el bloqueo y otro que no. F1, F3, F10 y Alt+F4 llegan al PC, la ventana no se cierra y el bloqueo se quita al cambiar de ventana.
- **Sin comprobar**: el T480s del autor. Se espera que deje poner el bloqueo.

## Archivos protegidos

No toca ninguno.
