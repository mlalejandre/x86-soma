# Parche 395 · El llavero: las claves de la IA, del correo y /etc/secreto cifradas con tu contraseña

**Hace falta `make`.** Requiere el 394.

```
python3 parche_395_llavero.py
python3 parche_395_llavero.py --comprobar
```

Para quitarlo, primero `bloqueo quitar` en SOMA (descifra los archivos) y luego `python3 parche_395_llavero.py --revertir`. Si
reviertes con el llavero puesto, esos archivos quedan cifrados y SOMA no los puede leer.

## Cómo lo hacen Linux y macOS, y qué hace SOMA

Hay dos niveles:

1. **Secretos del sistema**, como la WiFi. En macOS van en el llavero del sistema; en Linux, en un archivo que solo lee root
   (NetworkManager). La red se conecta en la pantalla de inicio, antes de que nadie escriba la contraseña.
2. **Secretos del usuario**, como el correo y las claves de servicios. Van en un llavero cifrado con la contraseña de la sesión
   (el llavero de inicio de sesión de macOS, GNOME Keyring, KWallet), que se abre al iniciar sesión.

SOMA hace lo mismo:

* La WiFi (`/etc/wifi.conf`) sigue como secreto del sistema: se conecta al arrancar.
* `/etc/llm.conf` (las claves de los proveedores de IA), `/etc/correo.conf` (la cuenta de correo) y todo `/etc/secreto/` van al
  **llavero**: con contraseña de sesión puesta, se guardan cifrados y se abren con el primer desbloqueo tras arrancar. Bloquear la
  pantalla no cierra el llavero; apagar, sí.

Sin contraseña, todo funciona como antes.

## Cómo funciona

* **La primera vez** que pones contraseña (o desbloqueas con una puesta en el 394) se crea el llavero:
  * una clave maestra aleatoria de 16 bytes, que cifra los archivos con AES-128-GCM;
  * esa clave, envuelta con otra derivada de tu contraseña, en `/etc/secreto/llavero.key`;
  * los archivos que ya existían se cifran en ese momento.
* **Cifrado transparente.** El VFS cifra al escribir y descifra al leer, así que el LLM, el correo y `cat` siguen funcionando igual.
  En el disco solo hay `SOMALLV1` seguido de datos cifrados.
* **Antes del primer desbloqueo** esos archivos no se pueden leer (para quien pregunte, «no encontrado») ni escribir. No se
  pierde nada: no se sobrescriben con una configuración vacía. Al desbloquear, el LLM vuelve a leer su configuración.
* **Cambiar la contraseña** solo vuelve a envolver la clave maestra (como los «keyslots» de LUKS): los archivos no se tocan.
* **`bloqueo quitar`** descifra todo y después borra la clave y la contraseña.
* El archivo de la contraseña pasa a la **versión 2**. La clave del llavero y el verificador salen de PBKDF2 por separado (HMAC
  con dos etiquetas distintas), así que del archivo no se puede sacar la clave. La versión 1 del 394 guardaba PBKDF2 tal cual: se
  sigue aceptando y se rehace como v2 en el primer desbloqueo.

## Límites

* No es un disco cifrado (FileVault, LUKS): la WiFi y el resto de archivos siguen en claro en el disco.
* Si SOMA arranca sin escritorio, no hay pantalla de desbloqueo y el llavero sigue cerrado. Sin desbloquear, la IA y el correo
  no tienen sus claves.
* Al quitar la contraseña, los archivos vuelven a quedar en claro.

## Archivos

* `src/core/llavero.c` y `llavero.h` (nuevos): cifrado y envoltura (funciones puras) y el estado del núcleo.
* `src/fs/fs.c`: los ganchos del llavero en `vfs_read`, `vfs_read_alloc` y `vfs_write`, y el acceso en crudo. Si no hay
  llavero, los ganchos están vacíos y no cambia nada; las pruebas de `fs` no lo enlazan.
* `src/core/sesion.c` y `sesion.h`: versión 2 y `sesion_desbloquea`.
* `src/ui/gui_bloqueo.c`: abrir, crear, cambiar y quitar el llavero.
* `src/core/kernel.c`: `llavero_init` tras `vfs_init`.
* `src/agent/llm.c` y `llm.h`: `llm_conf_recarga`.
* `Makefile`: `llavero.o` y la prueba.

## Pruebas

* `tests/test_llavero_395.c` (44 comprobaciones, en `make test`):
  * qué rutas van cifradas (la WiFi y los archivos del propio llavero no);
  * cifrar y descifrar, que no quede nada en claro, y que un nonce distinto dé un cifrado distinto;
  * otra clave, un bit cambiado, la etiqueta tocada y un archivo cortado;
  * envolver y desenvolver, y cambiar la contraseña sin tocar los archivos.
* `tests/test_sesion_394.c` (60): el formato v2, la clave del llavero comparada con `hashlib`, y que el archivo v1 sigue sirviendo
  para entrar. `test_fs` sigue pasando (106).
* En QEMU, con el mismo disco en cuatro arranques:
  1. Se escriben `/etc/llm.conf`, `/etc/secreto/nota.txt` y `/etc/wifi.conf` y se pone la contraseña. En la imagen del disco, vista
     desde el anfitrión, no aparece ninguno de los dos secretos (ni el escrito antes del llavero); la WiFi sí.
  2. Arranca bloqueado: `cat` no los encuentra y `write` se rechaza. Tras desbloquear, se leen; la WiFi, siempre.
  3. Cambio de contraseña: «clave nueva (los archivos no cambian)».
  4. La vieja se rechaza y la nueva abre. `bloqueo quitar` descifra y borra `llavero.key` y `sesion.conf`.
* `make ci` y las dos arquitecturas con `-Werror` (gcc 12, 13 y 14).
