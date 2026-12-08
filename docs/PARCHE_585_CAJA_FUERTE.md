# Parche 585 — La caja fuerte: una carpeta de Mi unidad cifrada

<!-- SOMA_585_CAJA_FUERTE -->

Segunda sugerencia de la valoración del sistema: **cifrar el disco**. El autor eligió el alcance «caja fuerte»: una carpeta cifrada
que se abre con la contraseña de la sesión, sin cambiar el arranque ni tocar los datos que ya existen.

## El cambio

- **`/usuario/Caja fuerte`** (en Mi unidad, la que ve el gestor de archivos): todo lo que se guarda dentro, desde cualquier
  aplicación o desde el gestor, va **cifrado con AES-128-GCM** con la clave maestra del llavero de la sesión (la del parche 395, en el
  mismo formato `SOMALLV1`). Al leer se descifra. Desde Windows o macOS se ve la carpeta, pero los archivos son ilegibles.
  - Sin contraseña de sesión no se puede guardar nada en ella (sería guardarlo en claro). Hasta el primer desbloqueo tras arrancar,
    la caja está **cerrada**: no se lee ni se escribe.
  - La carpeta se crea sola al poner la contraseña o al desbloquear.
  - Mover un archivo dentro o fuera (gestor de archivos) lo copia cifrando o descifrando y borra el original; un renombrado nunca
    mete ni saca nada de la caja ni mueve la caja misma. El Compresor no extrae dentro (escribe en claro).
  - exFAT no distingue mayúsculas: `caja FUERTE` es la misma carpeta y también va cifrada.
  - No se puede quitar la contraseña con archivos en la caja (su clave se iría con el llavero); cambiarla sí (la clave maestra no
    cambia).
- **Límites**, dichos claro: los **nombres** de archivos y carpetas no van cifrados (exFAT los guarda tal cual); cada archivo, hasta
  32 MB (se cifra entero en memoria); el reproductor no reproduce vídeos de la caja.
- Orden **`caja`**: estado (sin contraseña, cerrada o abierta, y cuántos archivos), `caja escribe <nombre> <texto>`,
  `caja lee <nombre>`, `caja mete /usuario/<ruta>` (cifra y borra el original) y `caja saca <nombre>` (copia descifrada a Mi unidad).

## Comprobado

- `tests/prueba_caja_585.py` (nueva): QEMU con un pendrive de SOMA de verdad (`tools/soma_disco.py`, por USB). Sin contraseña no
  guarda; se pone la contraseña en la pantalla de bloqueo con teclas del monitor de QEMU; guarda y lee una nota, mete un archivo de
  Documentos; con la máquina apagada, desde fuera con el lector exFAT de `soma_disco.py`, la nota y el archivo están en el disco
  cifrados (`SOMALLV1`, sin el texto en claro) y el archivo ya no está en Documentos; al arrancar otra vez sin desbloquear, la caja
  está cerrada y no se lee ni se escribe. 12 de 12.
- `test_llavero_395`: las rutas de la caja (mayúsculas, `.` y `..`, la carpeta misma, nombres parecidos).
- Pruebas del Compresor (`test_arc_*`). Necesita `make`.
