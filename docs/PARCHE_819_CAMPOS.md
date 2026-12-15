# Parche 819: seleccionar, copiar, cortar y pegar en los campos de texto del navegador

Marca: `SOMA_819_CAMPOS`. Segundo paso del primer punto del plan del navegador, tras el 818 (seleccionar texto de la página).

## Lo que cambia

En un campo de texto de una página (`<input>`, `<textarea>`), como en Chrome:

| Cómo | Qué hace |
|---|---|
| **Arrastrar** dentro del campo | selecciona |
| **Doble clic** | la palabra; en una contraseña, toda |
| **Triple clic** | todo el campo (en un área de texto, la línea) |
| **Mayús + ← → ↑ ↓, Inicio o Fin** | alarga la selección |
| **← o →** con algo seleccionado | deja el cursor al principio o al final de lo seleccionado |
| **Ctrl+A** | todo el campo. En la barra de direcciones, toda la dirección; fuera de un campo, la página (818) |
| **Ctrl+C / Ctrl+X** | copian / cortan lo seleccionado |
| **Ctrl+V** | pega de una vez en el sitio del cursor, sustituyendo lo seleccionado. Antes se tecleaba carácter a carácter y se perdían las tildes |
| **Escribir o borrar** con algo seleccionado | lo sustituye |
| **Botón derecho** en un campo | Cortar, Copiar, Pegar y Seleccionar todo |

- Al pegar en un campo de una línea, los saltos de línea pasan a ser blancos. `maxlength` se respeta.
- Una contraseña nunca se copia ni se corta.
- La selección se ve con el mismo azul que la de la página. En un área de texto se pinta línea a línea; en una contraseña, sobre
  los puntos.
- Mayús+Tab ya va al campo anterior: las teclas llevan por fin los modificadores (Mayús y Ctrl), también para el `keydown` de
  la página.

Arreglado de paso, en el 818: el menú del botón derecho tenía sitio para 8 opciones. Con texto seleccionado sobre una imagen con
enlace son 9 y se salía del vector. Ahora caben 16.

## Cómo

- `web_dom.h`: `sel_anc` en el nodo: el otro extremo de la selección más uno (0 = no hay). El cursor sigue siendo `sel`.
- `web_page.c`:
  - `text_edit` recibe los modificadores. Mayús más un movimiento pone el ancla; borrar, escribir, Intro (en un área de texto)
    y pegar sustituyen lo seleccionado.
  - Dos teclas que no son caracteres: `WPK_CORTAR` y `WPK_PEGAR` (con el texto en `utf8`). No disparan `keydown` ni `keypress`.
  - `wp_sel` mira primero el campo con el foco (`sel_campo`) y `wp_sel_text` da lo seleccionado en él.
- `web_layout.c`: el fondo de la selección en `CTL_TEXT`, `CTL_PASSWORD` y `CTL_TEXTAREA`, antes que las letras.
- `browser.c`:
  - `browser_clip_op` copia, corta y pega en el campo.
  - Ctrl+A va antes que la barra de direcciones.
  - Las teclas llevan los modificadores.
  - El menú del botón derecho tiene sus opciones para un campo.

## Pruebas

- `tests/test_web_campos_819.c` (en `make test`, 9 comprobaciones): el pintado.
  - Sin el foco no hay azul.
  - Con el foco, justo «dos»; con el ancla y el cursor al revés, lo mismo.
  - La contraseña entera, por puntos.
  - Dos franjas en un área de texto.
- `tests/test_campos_819.py` (23 comprobaciones): lo que une la interfaz y el motor.
- `navegador campos` en QEMU, con el motor aislado: «BIEN: 8 de 8». Prueba la palabra, pegar sobre lo seleccionado, Mayús+flecha,
  cortar, escribir encima, pegar varias líneas en un campo de una línea, que la contraseña no se copie y arrastrar dentro del campo.
