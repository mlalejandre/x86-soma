# Parche 482 · Horizonte (H10c): activación

**Opcional.** Aplícalo solo si quieres que SOMA Horizonte sea el escritorio por defecto. Sin él, todo lo de la serie sigue ahí
y se enciende con `escritorio horizonte on`.

## Qué hace

| Situación al arrancar | Antes | Con este parche |
|---|---|---|
| Instalación nueva (sin `/etc/escritorio.conf`) | escritorio clásico | **Horizonte con el orbe mínimo** |
| `/etc/escritorio.conf` con `HORIZONTE 0` o `1` | lo que diga | lo que diga (no se toca) |
| `/etc/escritorio.conf` de antes, sin esa línea | escritorio clásico | clásico y **una tarjeta, una sola vez**: «SOMA tiene un escritorio nuevo» con **Probar el nuevo** (Intro) y **Seguir como estoy** (Esc). La elección se guarda; si se ignora, cuenta como «seguir como estoy». |
| Arranque de prueba (QEMU con `opt/soma/cmds`, `selftest`, `url`, `sin_asistente`...) o AArch64 | — | no cambia nada (el mismo criterio que el asistente de primeros pasos): las pruebas del proyecto siguen viendo el escritorio clásico |

- `/etc/escritorio.conf` guarda ahora siempre las líneas `ORBE 0|1` y `HORIZONTE 0|1` (son una elección).
- La ayuda de Horizonte (F1) tiene **«Escritorio de siempre»** abajo a la izquierda: vuelve al clásico al momento, sin cerrar
  nada, y avisa de cómo volver (`escritorio horizonte on`).
- README (la sección de Horizonte), `CLAUDE.md` (el mapa del código de Horizonte), el informe `docs/HORIZONTE_FINAL.md` y el
  índice, al día.

## Pruebas

| Prueba | Resultado |
|---|---|
| QEMU, disco con `escritorio.conf` de antes (sin la línea): sale la tarjeta; Intro → Horizonte con el orbe mínimo y el saludo nuevo (también si el saludo ya estaba escrito: se cambia) | PASS |
| QEMU, disco vacío y arranque normal (sin opciones de prueba): Horizonte encendido debajo del asistente de primeros pasos | PASS |
| `make hz-check` (arranques de prueba: el clásico de siempre al empezar) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_482_hz_activa.py --revertir` y `make`. Las instalaciones que ya guardaron `HORIZONTE 1` seguirán con Horizonte
hasta `escritorio horizonte off`.
