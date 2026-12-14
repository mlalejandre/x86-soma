# Parche 798 — la imagen del pendrive se construye en GitHub

Un flujo de trabajo (`.github/workflows/imagen.yml`) que arma la **imagen del pendrive** (`imagen/soma-…-x86_64-usb.img.xz`, la
que se graba con balenaEtcher o Rufus) en GitHub, sin Mac y sin Docker local. Es lo que faltaba después de que el 796 llevara la
**ISO del núcleo** a Actions: ahora las dos cosas que se descargan se hacen solas.

## Por qué

Hasta ahora, para tener la imagen del pendrive había que compilar en el Mac con Docker (`construyeimagen.py` o
`publicar.py --imagen`). La CI solo compilaba el núcleo y la ISO. Quien quiera probar SOMA sin compilar nada solo tenía la ISO
(el núcleo sin particiones); la imagen completa —con SISTEMA, DATOS, MODELOS y USUARIO— no estaba en GitHub.

Además, el flujo **incluye el modelo local** LFM2.5-350M (parche 797) con su SHA-256: se baja con `tools/baja_lfm2.py` y
`construyeimagen.py --carpeta` lo mete en la raíz de la partición MODELOS. Así la IA local funciona sin red y sin copiar nada.

## Cómo se usa

1. Sube tus commits a `main`.
2. En GitHub: **Actions → Imagen del pendrive → Run workflow** (rama `main`).
   - *Incluir el modelo local*: marcado por defecto (229 MiB más de imagen y de descarga). Desmárcalo si solo quieres SOMA.
   - *Publicar la imagen como Release*: si lo marcas, crea (o completa) la Release `imagen-AAAA-MM-DD`.
3. Al terminar, en la ejecución: **Artifacts → soma-imagen-pendrive**, con:
   - `soma-<versión>-x86_64-usb.img.xz`,
   - su `.sha256`,
   - `LEEME.md` (las instrucciones para grabarla).
4. Grábala con balenaEtcher o Rufus, o en Linux con `xz -dc imagen.img.xz | sudo dd of=/dev/sdX bs=4M status=progress`.

También se lanza al subir una etiqueta: `git tag v0.4.0` y `git push origin v0.4.0` construye la imagen **y** publica la
Release `imagen-<fecha>`. (La Release se crea con `gh release` dentro del propio flujo, con el `GITHUB_TOKEN`; no hace falta
ningún secreto.)

## Qué hace exactamente

- Instala gcc, make, binutils, python3, python3-pil, grub-common, grub-efi-amd64-bin, xorriso y mtools.
- Si toca el modelo: `python3 tools/baja_lfm2.py` (descarga LFM2.5-350M-Q4_K_M.gguf y la licencia LFM Open en `modelos/`, con
  SHA-256).
- `python3 construyeimagen.py --carpeta --local`: compila `t480s-usb` (BOOTX64.EFI con GRUB, el núcleo y los programas) y
  escribe `imagen/` con la imagen xz, su `.sha256` y el `LEEME.md`.
- Sube los tres archivos como artifact (30 días).
- Si se pide publicar, `gh release create` (o `upload --clobber` si ya existe) con la etiqueta `imagen-AAAA-MM-DD`, que es la
  misma convención que usa `publicar.py --imagen`.

## Pruebas y riesgos

- No hay prueba automática de un flujo de GitHub. Sí se comprueba aquí: el YAML es válido; `tools/audit.py --strict` sigue en
  `bien`; y el camino que ejecuta el flujo (`baja_lfm2.py` + `construyeimagen.py --carpeta --local`) es el mismo que usa el
  autor en local (lo hemos ejecutado por partes en Windows: la de imagen, en `tests/test_soma_disco_267.py`).
- **Tiempo y tamaño**: el flujo tarda más que la ISO (compila x86_64, baja 229 MiB y comprime la imagen): unos 10-20 minutos. La
  imagen xz ocupa más que la de siempre (el modelo pesa 229 MiB). Solo se lanza a mano o con una etiqueta; no en cada push.
- **Coincidencia con `publicar.py --imagen`**: usa la misma Release `imagen-<fecha>`. Si ambos se lanzan el mismo día, el que
  llegue después sobreescribe los mismos nombres de archivo (el flujo usa `--clobber`; `publicar.py` sube la suya). No es un
  error, pero lánzalos en días distintos o usa uno solo.
- **El modelo va en la imagen, no en git**: `imagen/` y `modelos/` siguen fuera del repositorio (el flujo lo baja en cada
  ejecución).
