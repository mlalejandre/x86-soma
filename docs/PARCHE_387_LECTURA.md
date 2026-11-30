# Parche 387 · Lo que un agente no puede leer: discos en crudo y la cuenta de correo

**Hace falta `make`** (cambian `src/agent/shell.c` y `src/fs/fs.c`). Requiere el 386.

```
python3 parche_387_lectura.py
python3 parche_387_lectura.py --comprobar
```

Para quitarlo: `python3 parche_387_lectura.py --revertir`.

## El problema

Es el punto 2 de la auditoría de seguridad. El VFS impide desde el 193 que un agente lea los secretos (la PMK de la WiFi, el
historial, la configuración del LLM, `/etc/secreto/`), y `sector_read` solo le deja leer la zona libre del disco (122). Pero quedaban
tres caminos:

1. **Ordenes que leen el disco por debajo del VFS.** `blk read <dev> <lba>`, `ahci read`, `nvme read` y `fat ls|cat|get` están
   marcadas como seguras para el agente y no miraban quién las pedía. Con ellas se leía cualquier sector de cualquier disco, también
   el del sistema: la PMK, las claves del LLM y del correo, la memoria. Una página web con instrucciones para el agente bastaba
   (`curl` o `search` traen el texto, el modelo obedece).
2. **La contraseña del correo.** `/etc/correo.conf` la guarda en base64 (`clave64=`), que no es cifrado, y no estaba en la lista de
   secretos: `cat /etc/correo.conf` desde un agente la enseñaba.
3. **`/etc/secreto/` sin la barra.** El VFS encuentra `etc/secreto/x` igual que `/etc/secreto/x`, pero el filtro solo reconocía la
   forma con barra.

## Qué cambia

* `src/agent/agent_lectura.h` (nuevo, protegido): dos funciones puras.
  * `agent_nombre_secreto(ruta)`: la lista de secretos de siempre más `/etc/correo.conf`. La ruta se normaliza antes de comparar
    (`//`, `/./`, `/../`, sin barra inicial); si no se puede normalizar, se trata como secreta.
  * `agent_orden_disco_cruda(orden, argumentos)`: `blk read|copy|test`, `ahci read|test`, `nvme read|test` y `fat` con cualquier
    suborden. Las mismas órdenes sin suborden (la lista de discos y su estado) siguen permitidas.
* `src/fs/fs.c`: `vfs_agent_secret` usa `agent_nombre_secreto` (el motor del navegador, igual que antes, también).
* `src/agent/shell.c`: el despachador rechaza esas órdenes a un agente con `AGENT_DENIED` y le dice qué usar en su lugar.
* `protected.txt` y `agent_protegidos.h`: `agent_lectura.h` entra en las dos listas (la auditoría estricta las compara).

El usuario no nota nada: desde el terminal todo funciona como antes.

## Pruebas

* `tests/test_agent_lectura_387.c` (47 comprobaciones, en `make test`): cada secreto con y sin barra, con `//`, `/./` y `/../`,
  rutas parecidas que sí se pueden leer (`/etc/correo.conf.bak`, `/etc/secretos.txt`, `/usuario/.../wifi.conf`), cada suborden
  bloqueada y las que no.
* `make ci` con gcc 14, y la prueba también con clang 18 (`-Werror`, ASan y UBSan).
* `make ARCH=x86_64 WERROR=1` y `make ARCH=aarch64 WERROR=1` desde cero, `boot-smoke` en las dos.
* `--revertir` deja el árbol idéntico.
