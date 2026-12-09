# Parche 653 — `rm` manda a la Papelera y `deshaz` vuelve atrás

<!-- SOMA_653_DESHAZ -->

- **`rm` en Mi unidad ya no borra para siempre**: manda a la Papelera, como el Escritorio y como «borra el acta»
  (`En la Papelera: agenda.md   (deshaz la devuelve; rm -f borra sin Papelera)`). `rm -f` borra de verdad. Fuera de Mi
  unidad (archivos del sistema) y para los agentes, `rm` sigue como antes.
- **`mv` dentro de Mi unidad** renombra (rápido, también carpetas); a una carpeta que existe la mete dentro con su nombre, y
  no pisa nada que ya exista. Antes leía y reescribía el archivo y no movía carpetas.
- **`deshaz`** (o `deshacer`) vuelve atrás lo último hecho con Mi unidad: un `mv`/renombrar (también los de una frase, «mueve
  la receta a Proyectos») o algo mandado a la Papelera (`rm`, `papelera mueve`, «borra el acta»). Otro `deshaz` después de
  deshacer un movimiento lo rehace. Si no hay nada: lo dice y explica para qué sirve.
- La ayuda lo sabe: «? cómo borro un archivo» propone `rm` y «? cómo deshago lo último», `deshaz`.

`deshaz_core.c` (puro, `tests/test_deshaz_653.c`) arma la orden inversa; la última operación se apunta en `rm`, `mv`,
`papelera mueve` y en la orquestación de frases (`orquesta.c`).
