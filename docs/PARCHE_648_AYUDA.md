# Parche 648 — Ayuda interactiva en la Terminal (LCM y modelo, no solo `help`)

<!-- SOMA_648_AYUDA -->

`help` enseña la lista de órdenes, pero quien no sabe cómo se llama una orden no sabe qué buscar. Ahora se pregunta como se
preguntaría a una persona:

```
? cómo comprimo una carpeta          ayuda: cómo se copia un archivo        ¿qué orden muestra la memoria?
? para qué sirve grep                ¿cómo descargo un archivo de una web a mi unidad?
```

## Cómo contesta (del más rápido al más lento; no ejecuta nada)

1. **La orden que se nombra** («para qué sirve grep», «cómo se usa listar»): su descripción y su uso, de la tabla de órdenes.
2. **Tareas habituales** (`ayuda_core.c`): comprimir, descomprimir, copiar, mover, renombrar, borrar (a la Papelera), crear
   carpetas y archivos, cambiar de carpeta, listar, buscar, leer, calcular, agenda, contactos, memoria, disco, red, procesos,
   hora, volumen, papelera, historial, limpiar la pantalla. Con la orden, su uso, un **ejemplo** y **cómo pedírselo a SOMA con
   una frase**.
3. **El LCM**: la orden que entiende para esa petición, sin ejecutarla (`lcm_sugiere`). La pregunta se pasa antes a petición
   («cómo puedo comprimir una carpeta» → «comprime una carpeta»; «cómo se copia» → «copia»).
4. **El modelo de lenguaje**, con la documentación **real** (descripción y uso) de las diez órdenes que más tienen que ver con
   la pregunta. Debe empezar por `ORDEN: ...` con un ejemplo real; la orden solo se propone si existe de verdad.
5. **Sin modelo**: las órdenes relacionadas, con su descripción.

La orden propuesta aparece **atenuada en la línea** como sugerencia («comprimir   (Tab la escribe)»): Tab la escribe, y si
se escribe otra cosa desaparece. No se deja escrita de verdad porque, al teclear encima sin mirar, «comprimir» + «para qué
sirve grep» acababa siendo otra orden (pasó probándolo).

Las preguntas «cómo...» solo van a la ayuda si hablan del equipo (archivos, carpetas, órdenes, comprimir, agenda, red...):
«¿cómo hago una tortilla?» sigue siendo para SOMA. Las de la pantalla («¿cómo hago esto?») siguen mirando la pantalla.

## Archivos

- `src/agent/ayuda_core.c/.h` (puro): reconocer la pregunta, pasarla a petición, las tareas, la orden nombrada y la
  puntuación de las órdenes. Prueba: `tests/test_ayuda_648.c` (37 comprobaciones).
- `src/agent/ayuda.c`: el motor (órdenes `ayuda` y `?`), `lcm_sugiere` en `lcm_soma.inc`, `shell_command_uso` en `shell.c`.
- La Terminal del escritorio (`gui.c`, `gui_ventanas.c`: en segundo plano porque puede preguntar al modelo) y la de texto
  (`shell_run`). La sugerencia atenuada vive en `src/apps/term_ui.c` (`term_set_sugerencia`), que también usan las erratas
  del 647 (con Intro o Tab).

## Comprobado en QEMU

«? como comprimo una carpeta» (tarea), «? para que sirve grep» (orden nombrada), «? como se cuantos nucleos tiene el
procesador» (LCM: `cpus`), «? como descargo un archivo de una pagina web a mi unidad» (el modelo, con `descargar` y sus
vecinas como contexto; propone `descargar https://... Descargas/informe.pdf`).

## Lenguaje natural → orden (banco de la Terminal)

61 frases típicas de la Terminal por la cascada determinista de SOMA (archivos, acciones, correo, noticias, Wikipedia, red,
pantalla, compuestas y LCM): **55/61** con el LCM de fábrica y **59/61** con el reentrenado del 646 (no instalado: la puerta
lo rechaza por poco). Lo que falla con el de fábrica es la agenda y los contactos, que el reentrenado sí sabe.
