# Parche 400 · Primeros pasos: el asistente de configuración

**Hace falta `make`.** Requiere el 399.

```
python3 parche_400_primeros_pasos.py
python3 parche_400_primeros_pasos.py --comprobar
```

Es la primera parte del asistente. Las siguientes añaden pasos a la misma pantalla: **401** red y WiFi, **402** IA (en
este equipo, en la red local o un proveedor como Claude) y **403** memoria y embeddings, voz y detalles.

## Antes de nada: arreglo de la CI del 397

El 397 hizo que `ssh_app.c` y `vpn_app.c` pregunten al llavero (`llavero_existe`, `llavero_abierto`). Las pruebas
`test_sshapp_370` y `test_vpnapp_371` compilan esas aplicaciones en el anfitrión sin el núcleo y no tenían esas dos
funciones: en Linux x86_64 (la CI de GitHub) el `make ci` fallaba al enlazar; en el Mac esas pruebas se omiten y no se veía.
Este parche les añade las dos funciones de mentira, como ya tienen `kmalloc` o el portapapeles.

## Qué hace

Pantalla completa, con el fondo y la tarjeta de la pantalla de bloqueo, y una barra de progreso arriba:

1. **Bienvenida.**
2. **Teclado**: dos tarjetas, Español (España) y Inglés (EE. UU.). El cambio se aplica al momento y hay una caja para probar
   a escribir. Se guarda en `/etc/teclado.conf` y se aplica en cada arranque (`kernel.c`, después de `vfs_init`), salvo
   que la línea de GRUB diga `soma.teclado=es|us`. La orden `teclado es|us` también lo guarda ahora.
3. **Contraseña de la sesión**: «Poner contraseña» abre las pantallas de siempre (dos veces, de 4 a 64 caracteres) y crea
   el llavero; si ya hay una, «Cambiarla» o «Dejarla así».
4. **Resumen**: teclado, contraseña (y si el llavero está activo) y dónde está lo demás.

Teclas: Intro sigue, Esc sale («Ahora no»), Tab o las flechas izquierda y derecha cambian la opción, RePag vuelve atrás.
Con el ratón, clic en las tarjetas y en los botones (el asistente dibuja su propio puntero).

Al terminar o al salir se escribe `/etc/primeros_pasos.conf` (`hecho=1`) y ya no se abre solo. `primeros_pasos` lo abre
otra vez.

## Cuándo se abre solo

Solo si este SOMA no se ha configurado nunca: no existe ninguno de `primeros_pasos.conf`, `teclado.conf`, `llm.conf`,
`wifi.conf`, `secreto/sesion.conf`, `ayuda.conf`, `memoria.conf` ni `correo.conf` en `/etc`. Un SOMA que ya usas no lo verá
salvo con la orden.

Y nunca en un arranque de prueba. En x86_64, si QEMU pasa por `fw_cfg` alguno de `opt/soma/cmds`, `openurl`, `selftest`,
`url` o `sin_asistente`. Las herramientas de la CI que arrancan sin nada de eso, y que hacen clic y escriben, pasan ahora
`-fw_cfg name=opt/soma/sin_asistente,string=1`: `boot_smoke.py`, `cpu_matrix.py`, `idle_check.py`, `fault_check.py` y
`killtest.py`. En aarch64 no se abre solo (allí no hay `fw_cfg` para distinguir una prueba): se abre con la orden.

## Archivos

- `src/ui/primeros_logica.h`: lógica pura (cuándo abrir, `teclado.conf`, pasos, posiciones de los botones).
- `src/ui/gui_primeros.c`: la pantalla (se incluye en `gui.c` después de `gui_bloqueo.c`).
- `gui.c`: lo llama el bucle del escritorio justo después de la pantalla de bloqueo.
- `shell_seguridad.c` / `shell.c`: la orden `primeros_pasos`. `shell_apps.c`: `teclado` lo guarda.
- `tests/test_primeros_400.c`: cuándo se abre, `teclado.conf`, los pasos y que la tarjeta y los botones caben y no se pisan
  desde 640x480 hasta 3840x2160.

## Probado en QEMU

- Disco nuevo y sin `fw_cfg`: se abre solo; teclado español y «hola ñ» en la caja; contraseña «Ahora no»; resumen.
- Otro arranque con el mismo disco: no se abre y sale `TECLADO: espanol (/etc/teclado.conf)`.
- Contraseña desde el asistente: se crea el llavero y el resumen dice «Puesta · llavero activo».
- Con `opt/soma/cmds`: no se abre solo; `primeros_pasos` lo abre y Esc lo cierra.
