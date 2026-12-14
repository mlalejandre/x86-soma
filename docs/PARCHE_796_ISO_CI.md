# Parche 796 — la ISO se compila en GitHub

Un flujo de trabajo de Actions (`.github/workflows/iso.yml`) que compila la ISO de x86_64 y la deja como *artifact*. Sirve para
compilar y probar sin el Mac, y para bajar una ISO de cualquier rama o etiqueta sin montar el entorno en casa.

## Por qué

Compilar SOMA hoy significa tener GRUB, `xorriso`, `mtools` y un gcc que genere un núcleo freestanding: el autor lo hace en su Mac
con Docker, y el resto del mundo no. GitHub ya compila el núcleo en cada subida (`make ci`, `kernel-boot`), pero **no publica la
ISO**: el artefacto que se puede arrancar no se puede descargar de la CI. Este flujo lo añade sin tocar `ci.yml` ni la publicación.

## Cómo se usa

1. En GitHub: **Actions → ISO → Run workflow** (rama que se quiera). Tarda unos minutos.
2. O al subir una etiqueta: `git tag v0.3.773` y `git push origin v0.3.773` (solo si quieres; `publicar.py --imagen` sigue siendo
   el camino de la imagen del pendrive).
3. Al terminar, en la ejecución: **Artifacts → soma-iso**, con `soma.iso` y `soma.elf` (30 días).

La ISO se compila con `make ARCH=x86_64 WERROR=1` (el objetivo `all` genera `build/soma.iso` con GRUB) y pasa el mismo
`size-check` que la CI: si la imagen del núcleo se pasa del 90 % del límite, el flujo se pone en rojo y no se descarga.

## Por qué no en cada subida

Cada compilación de la ISO son unos minutos de máquina, y la CI ya tarda 10-20 minutos por subida. Dejarlo a mano (y a las
etiquetas) no gasta minutos de más y sigue estando a un clic. Si algún día se quiere en cada `push` a `main`, basta con añadir:

```yaml
on:
  push:
    branches: [main]
```

## Lo que no hace

- **No sustituye a `publicar.py`**: no hace `git push` ni crea Releases. Publicar sigue siendo cosa del autor.
- **No comprueba el arranque**: solo compila y mide. La CI de siempre (`ci.yml`) es la que arranca en QEMU.
- **No firma ni versiona** la ISO: el nombre es `soma.iso` y el `LEEME` de la imagen del pendrive no se toca (eso es
  `construyeimagen.py`, que sigue siendo local o `publicar.py --imagen`).

## Pruebas

No hay prueba automática de un flujo de GitHub, pero sí comprobaciones que se pueden hacer a mano:

1. `python3 tools/audit.py --strict` no se queja (el flujo no toca código).
2. El YAML es válido: GitHub lo rechaza en la pestaña Actions si no lo es; en local, `python3 -c "import yaml,sys;
   yaml.safe_load(open('.github/workflows/iso.yml'))"` si hay PyYAML.
3. La primera ejecución manual debe dejar el artifact con los dos archivos y el `size-check` en verde.
