# Parche 393 · Estabilidad: prueba de uso prolongado (fugas y corrupción de memoria) en cada `push`

**No hace falta `make`** para usar SOMA (no cambia el sistema). Añade `make soak-check`, una prueba y un paso de la CI. Requiere el 392.

```
python3 parche_393_prueba_larga.py
python3 parche_393_prueba_larga.py --comprobar
make soak-check
```

Para quitarlo: `python3 parche_393_prueba_larga.py --revertir`.

## Por qué

Es el apartado de estabilidad de la auditoría. Las pruebas que había miran el arranque, el reposo, un pánico o una función
concreta. Ninguna usaba el sistema un rato seguido, que es como aparecen las fugas lentas y la memoria que se va estropeando.

## Qué hace `make soak-check`

`tools/soak_check.py` arranca la imagen x86_64 en QEMU, con escritorio, y repite 12 veces (`SOAK_RONDAS=20` para más) la misma tanda:

* `escritorio prueba 2`: abrir y cerrar todas las ventanas;
* Python, JavaScript, compilar y ejecutar un programa en C (TinyCC, ring 3);
* hoja de cálculo nueva, poner una celda, calcular y cerrar;
* escribir, leer y borrar un archivo;
* el estado de los servicios aislados.

Tras cada ronda lee el montículo (`heap`) y falla si:

* hay un pánico, una `KHEAP: CORRUPCION` o un programa que muere por una excepción;
* el montículo no está íntegro en alguna ronda;
* en la segunda mitad de las rondas, lo usado crece más de 96 KiB por ronda o los bloques vivos más de 24 por ronda. La primera
  mitad no cuenta: ahí se llenan las cachés de fuentes, plantillas y ventanas.

La tabla de rondas que imprime sirve para ver dónde crece. Con `--registro archivo.txt` guarda la salida de la consola serie.

Hoy, con los parches hasta el 392, la memoria queda **plana**: unos 40 MiB y 1602 bloques de la ronda 3 a la 11.

## Cambios

* `tools/soak_check.py` (nuevo) y `make soak-check`.
* `tests/test_soak_393.py` (en `make test`, sin QEMU): la decisión con salidas fabricadas. Cubre una memoria plana, cachés que
  crecen al principio, una fuga de bytes, una fuga de bloques, la integridad mal, una corrupción, un pánico y rondas que faltan.
* `.github/workflows/ci.yml`: un paso más en el trabajo de x86_64, después de `fault-check`. Tarda menos de un minuto.

## Pruebas

* `make soak-check` sobre los parches 387-392: OK, sin crecimiento en la segunda mitad.
* Con `hoja nueva` sin `hoja cerrar`, la prueba ve los libros acumulándose (+216 KiB por ronda hasta 8 libros): así se ajustó la tanda.
* `make ci`.
