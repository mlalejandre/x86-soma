# Parche 403 · Primeros pasos: memoria y detalles

**Hace falta `make`.** Requiere el 402. Es la última parte del asistente.

```
python3 parche_403_primeros_memoria.py
python3 parche_403_primeros_memoria.py --comprobar
```

## Qué añade

Dos pasos entre **IA** y **Listo**. Usan filas de ajustes: un interruptor, un selector `< valor >` o un campo de texto.
Flechas arriba y abajo (o Tab) para moverse, izquierda y derecha para cambiar, Espacio para activar o desactivar; con el
ratón, clic (en un selector, la parte izquierda va hacia atrás y la derecha hacia delante).

**Memoria** (lo mismo que `memoria config`; se guarda en `/etc/memoria.conf` al pulsar Siguiente):
- Recordar lo que hablamos (`activa`).
- Aprender de lo que me cuentas (`ingesta`).
- Motor de embeddings (`emb_motor`): Automático, En este equipo o Un servidor. Con «Un servidor» aparece su dirección
  (`emb_url`, compatible con `/v1/embeddings`).

**Detalles** (se guarda al pulsar Siguiente):
- Zona horaria: recorre la lista de zonas de SOMA (`hora_pon_zona_i`, `/etc/hora.conf`).
- El reloj del equipo guarda UTC (Linux, Mac) u hora local (Windows) (`hora_pon_reloj_local`).
- En x86_64: leer en voz alta las respuestas del orbe (`voz_tts_set`, `/etc/habla.conf`).

## Además

- **AvPag salta el paso** en cualquier paso. Antes, con el teclado, no había forma de dejar la IA para luego sin cerrar el
  asistente. La línea de ayuda de abajo lo dice.
- El **resumen** añade «Memoria» y «Zona horaria». Con muchas filas las junta para que quepan sobre los botones (antes la
  última línea se montaba encima con 7 filas).

## Pruebas

- `tests/test_primeros_403.c`: el orden de los pasos, leer `memoria config` (sin confundir `sueno` con `sueno_s` ni `url`
  con `emb_url`, valor vacío, cortar sin pasarse), los ciclos de los selectores y que caben 4 filas sobre los botones.
- En QEMU, con un disco nuevo: memoria activa con servidor de embeddings, zona Canarias y reloj en hora local. En el
  arranque siguiente, `memoria config` dice `emb_motor=servidor` y `/etc/hora.conf` tiene `zona=Atlantic/Canary` y
  `reloj=local`. Con AvPag se recorren todos los pasos hasta el resumen.
