# Parche 543 — Si falta memoria para arrancar, el menú lo dice

<!-- SOMA_543_RAM_MINIMA -->

## El problema

La imagen del núcleo ocupa unos 42 MiB en memoria (código, datos y búferes estáticos; bajarlo es la fase 3 del plan). Con menos
de 64 MiB de RAM no cabe, y el que se queda sin memoria es GRUB, antes de que SOMA llegue a ejecutarse:

```
error: out of memory.
error: you need to load the kernel first.

Press any key to continue...
```

Solo en la pantalla, en inglés y sin decir qué hacer. Por la consola serie no salía nada, así que una prueba automática con poca
memoria parecía colgada.

## El cambio

`grub/grub.cfg` (el menú de QEMU, `build/soma.iso`):

- Una función `soma_no_carga` que enciende la consola serie en GRUB y escribe:

  ```
  SOMA no se ha podido cargar: lo mas probable es que no haya memoria suficiente.
  Hacen falta al menos 64 MiB de RAM (en QEMU, por ejemplo: -m 512M).
  ```

  Sin tildes: la consola de texto de GRUB no tiene garantizada la fuente.
- Las tres entradas arrancan (`boot`) solo si `multiboot` ha cargado el núcleo; si no, llaman a `soma_no_carga`.

Cuando la carga va bien no se ejecuta nada de esto: el menú, sus tiempos y las opciones de cada entrada son los de antes.
`grub/grub-t480s.cfg` (el pendrive) no cambia: ningún PC real con UEFI tiene tan poca memoria.

## Comprobado

| Prueba | Resultado |
|---|---|
| QEMU con `-m 48M` | el mensaje en pantalla y por la serie, tras el «error: out of memory» propio de GRUB |
| QEMU con `-m 512M` | arranca igual que antes, sin ningún mensaje nuevo |
| `python3 tests/test_grub_492.py` | 29 comprobaciones (dos nuevas: la función y que las tres entradas la usan) |

Aplicar sobre una copia limpia del 542, `--comprobar` y `--revertir` deja los archivos idénticos.

## Archivos

| Archivo | Cambio |
|---|---|
| `grub/grub.cfg` | la función y las tres entradas |
| `tests/test_grub_492.py` | dos comprobaciones |
| `README.md` | una línea en *Puesta en marcha*: el mínimo de RAM |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |
