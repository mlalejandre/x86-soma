# Parche 1633: modo diagnóstico del arranque

<!-- SOMA_1633_DIAGNOSTICO -->

Va encima del 1632.

## La entrada nueva de GRUB

**SOMA - Diagnóstico del arranque (guarda un informe en el pendrive)**, en el menú que sale con la tecla `m`. Arranca lo mismo que el escritorio, pero:

- se ve el texto en vez del logo;
- en **cada etapa**, desde que hay pendrive, guarda el registro entero en `ARRANQUE.TXT` de la unidad *SOMA*. Aunque se corte la corriente, está hasta la etapa en la que se quedó;
- si una etapa no acaba en **90 segundos**, escribe en qué función está parada y reinicia en caliente. El arranque siguiente guarda también eso, por la caja negra (1632).

## Y solo, cuando hace falta

GRUB apunta en el pendrive que empieza un arranque, y SOMA lo borra al llegar al escritorio. Si el anterior se quedó a medias:

| Arranque | Qué arranca |
|---|---|
| El siguiente | El diagnóstico |
| Si tampoco llega | El modo a prueba de fallos, que guarda el informe |
| Si tampoco | El menú, para elegir |
| Después | Como siempre, sin insistir |

En cuanto uno llega al escritorio, todo vuelve a cero. No depende de ningún driver de SOMA. Si había una versión nueva a prueba, manda la vuelta a la anterior (586).

Apagar el equipo en mitad del arranque también cuenta como «a medias»: el siguiente será el de diagnóstico, que acaba en el mismo escritorio.

## Qué cuesta en un arranque normal

Una escritura pequeña de GRUB y otra de SOMA, ya en el escritorio. Nada más: los volcados por etapa son solo del modo diagnóstico.

## Otros cambios

- En el modo a prueba de fallos también se guarda `INFORME.TXT`. Antes no, y es cuando más falta hace.
- Una etapa que pasa de 30 segundos lo dice en pantalla, en cualquier modo.
- `soma.cuelga=N` deja parada a propósito la etapa N. Es para las pruebas.
- **Hay que grabar la imagen nueva**: `ARRANQUE.TXT` es un hueco que pone `construyeimagen.py`. En un pendrive antiguo, el resto funciona y ese archivo no se guarda.

## Pruebas

- `tests/test_diag_1633.c`: el bloque de GRUB: cambiar una variable no toca las demás, ni con basura dentro.
- `tests/test_diag_1633.py`: GRUB y SOMA se entienden (con `grub-editenv`), y la escalera de la tabla, ejecutando el trozo de verdad de `grub-t480s.cfg`.
- `tests/prueba_diag_1633.py`, en QEMU con UEFI y desde un pendrive: se cuelga antes de tener disco, se cuelga con disco y un arranque normal.
