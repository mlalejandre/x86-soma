# Parche 605 — Copias de seguridad cifradas e incrementales

<!-- SOMA_605_COPIAS -->

Sugerencia 12 de la valoración. Solo había puntos de control del sistema de archivos: nada protegía Mi unidad de perder el
pendrive o de un borrado.

## Cómo funciona

- `copia hacer /usb/<medio> clave <contraseña>` copia **Mi unidad** entera en `SOMA-copias` de esa memoria USB, en segundo plano
  (`copia estado` dice cómo va). La Papelera no se copia.
- **Incremental**: cada copia es una carpeta con su fecha. Un archivo que no ha cambiado desde la copia anterior (mismo SHA-256) no
  se vuelve a guardar: el índice apunta a la copia donde ya está. Cada índice es completo, así que cualquier copia se restaura
  sola.
- **Cifrada**:
  - la clave sale de la contraseña con PBKDF2-SHA256 (200 000 vueltas y una sal al azar);
  - cada archivo y cada índice van cifrados con el cifrado del llavero (AES-GCM, nonce al azar por archivo);
  - en el USB no se lee ni el contenido ni los nombres de los archivos;
  - una contraseña mala se detecta antes de tocar nada.
- **Restaurar**: `copia restaura /usb/<medio> [copia AAAA-MM-DD_HHMMSS] [<ruta>|todo] [en-su-sitio] clave <contraseña>`.
  - Un archivo o una carpeta, o todo, de la última copia o de la que se diga.
  - Sin `en-su-sitio` va a `/usuario/Restaurado <copia>` y no pisa nada; con `en-su-sitio` vuelve a su ruta.
- `copia lista /usb/<medio>` enseña las copias que hay.

Las carpetas compartidas de la red llegarán con el cliente SMB (sugerencia 19).

## Comprobado

`tests/prueba_copias_605.py` (nueva, QEMU con un pendrive de SOMA de verdad y una memoria USB exFAT de destino; todo se mira desde
fuera con el equipo apagado):

- primera copia: 3 archivos (295 KB); se cambia uno y la segunda solo guarda ese (1 de 3);
- en el USB no aparece en claro ni el contenido ni los nombres;
- un archivo borrado para siempre (Papelera vaciada) vuelve idéntico a su sitio;
- «todo» restaura la última versión de cada archivo en una carpeta aparte;
- con una contraseña mala no se restaura nada (6/6).

x86_64 y aarch64 compilan sin avisos. Necesita `make`.
