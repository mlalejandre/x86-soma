# Parche 394 · Pantalla de bloqueo con contraseña

**Hace falta `make`.** Requiere el 393.

```
python3 parche_394_bloqueo.py
python3 parche_394_bloqueo.py --comprobar
```

Para quitarlo: `python3 parche_394_bloqueo.py --revertir`. Si ya habías puesto contraseña, el archivo `/etc/secreto/sesion.conf` queda
en el disco pero no se usa.

## Por qué

Es el punto 5 de la auditoría y la segunda mejora de experiencia de usuario. SOMA no tenía contraseña ni bloqueo: quien se sentara
delante del portátil (o encontrara el pendrive arrancado) tenía el escritorio, el correo, la IA y los archivos.

## Cómo se usa

Desde el terminal:

| Orden | Qué hace |
|---|---|
| `bloqueo contrasena` | Poner o cambiar la contraseña. **Se escribe en la pantalla de bloqueo**, con puntos: nunca pasa por el terminal ni queda en el historial. Para cambiarla, primero pide la actual. |
| `bloqueo` | Bloquear ya. |
| `bloqueo quitar` | Quitar la contraseña (pide la actual). |
| `bloqueo minutos N` | Bloquear tras N minutos sin tocar el teclado ni el ratón (10 por defecto; `0` = nunca). |
| `bloqueo estado` | Si hay contraseña y cuántos minutos. |

Con contraseña puesta:

* **el escritorio arranca bloqueado**;
* **se bloquea solo** tras los minutos sin actividad, salvo con una aplicación a pantalla completa (vídeo, juego);
* tras 3 fallos seguidos hay que esperar 1, 2, 4… hasta 30 segundos entre intentos.

Mientras está bloqueado ni la tecla Windows (el orbe), ni F1, ni el dictado hacen nada, y no se dibuja nada encima.

## Seguridad

* La contraseña **no se guarda**. En `/etc/secreto/sesion.conf` va PBKDF2-HMAC-SHA256 con una sal aleatoria de 16 bytes y 20.000
  iteraciones (el número va en el archivo, así que se podrá subir más adelante sin invalidar contraseñas). La comparación es en
  tiempo constante.
* Un **agente** no puede usar `bloqueo` (es una orden de persona) ni leer el archivo (está en `/etc/secreto/`).
* De paso, una capa más: la regla «un agente no modifica `/etc`» estaba **orden por orden** en el shell (`write`, `rm`, `cp`,
  `mv`, `touch`, redirecciones, `descargar`…). El VFS, por el que pasa todo, solo le prohibía `/agent/`. No he encontrado ninguna
  orden que se la salte hoy (por ejemplo, `hoja guardar` ya se limita a `/usuario` y `/tmp`), pero bastaba con que una nueva se
  olvidara de comprobarlo para que un agente pudiera borrar la contraseña o reescribir `/etc/llm.conf` y mandar las
  conversaciones a otro servidor. Ahora el VFS rechaza a un agente cualquier escritura o borrado de los secretos
  (`agent_lectura.h`) y de `/etc/bloqueo.conf`, venga de donde venga.
* **Límite:** el bloqueo protege la sesión, no el disco. Los archivos siguen sin cifrar: quien saque el disco y lo lea en otro
  ordenador los ve. Cifrar los secretos con una clave derivada de esta contraseña es el siguiente paso.

## Archivos

* `src/core/sesion.c` y `sesion.h` (nuevos): PBKDF2-HMAC-SHA256, formato del archivo, verificación, espera tras fallos y ajustes.
* `src/ui/gui_bloqueo.c` (nuevo, se incluye en `gui.c`): la pantalla, la lectura con puntos y la inactividad.
* `src/ui/gui.c`, `gui.h` y `gui_ayuda.c`: la llamada en el bucle del escritorio, la petición desde la orden, y nada encima.
* `src/agent/shell_seguridad.c` y `shell.c`: la orden `bloqueo`.
* `src/fs/fs.c` y `src/agent/agent_lectura.h`: `agent_no_modifica`.
* `Makefile`: `sesion.o` y la prueba.
* `tests/test_ayuda_maquina_294.c`: la variable `gui_bloqueo_activo` en sus sustitutos (la prueba incluye `gui_ayuda.c`).

## Pruebas

* `tests/test_sesion_394.c` (50 comprobaciones, en `make test`):
  * vectores del RFC 7914 (`passwd`/`salt`, 1 iteración; `Password`/`NaCl`, 80.000) y uno de `hashlib` con las 20.000 de SOMA;
  * el archivo exacto que se escribe;
  * contraseñas correctas e incorrectas, y archivos estropeados (que nunca dejan entrar);
  * los límites de longitud, la espera tras fallos y los minutos.
* `tests/test_agent_lectura_387.c`: 9 comprobaciones más para `agent_no_modifica`.
* En QEMU, de punta a punta:
  * `bloqueo contrasena`, escribirla dos veces: se guarda;
  * un agente no puede borrarla, poner `minutos=0` ni usar `bloqueo`;
  * con `bloqueo`, una contraseña mala da «Contraseña incorrecta» y la buena desbloquea;
  * con `bloqueo minutos 1` y un minuto sin tocar nada, se bloquea sola;
  * capturas de pantalla: el reloj, la tarjeta y los puntos, sin la tarjeta de consejos encima.
* `make ci`, las dos arquitecturas con `-Werror` (gcc 12, 13 y 14), `boot-smoke`, `sbx-check` y `soak-check`.
