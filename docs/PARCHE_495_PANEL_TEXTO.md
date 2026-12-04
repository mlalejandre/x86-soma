# Parche 495 · Se ve todo lo que escribes a SOMA y la conversación se desplaza

Petición del propietario: «cuando el usuario escribe algo a SOMA solamente puede ver los caracteres primeros cuando pasa del
tamaño del cuadro de diálogo, el resto no se ve; la barra de desplazamiento vertical de SOMA no funciona, no se mueve ni con el
ratón ni con las flechas de dirección».

## Por qué pasaba

1. **El campo del panel era una sola línea** que se cortaba con «…»: a partir de unos 45 caracteres no se veía lo que se iba
   escribiendo. Además el campo solo admitía **159 caracteres** (SOMA admite 255): lo que se escribía después se perdía sin aviso.
2. **La pregunta, en la conversación, se cortaba a tres líneas.**
3. **La barra no se movía** porque la función que desplaza (`pr_desplaza`) comprobaba el texto del teleprompter antiguo (`pr_n`),
   que en el panel nuevo siempre es 0: la rueda y las flechas llegaban, pero se descartaban. Y la barra no se podía coger con el
   ratón (solo se dibujaba).

## Qué cambia

- El campo **crece con lo escrito**, hasta 4 líneas; si hay más, se ven las últimas (donde se escribe) y una marca arriba a la
  derecha dice que hay más. Admite los 255 caracteres de SOMA; cerca del límite sale «224/255» (en ámbar al llegar).
- La pregunta, en la conversación, se ve entera (hasta 6 líneas).
- La conversación se desplaza con **la rueda, las flechas (↑ ↓), RePág/AvPág y arrastrando la barra** con el ratón.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU: 224 caracteres escritos en el panel (antes se paraba en 159, a media frase) | se ven las 4 últimas líneas, «224/255» |
| QEMU: respuesta de 40 párrafos; ↑ ocho veces | sube del párrafo 40 al 23 |
| QEMU: rueda del ratón | sube hasta el párrafo 16 |
| QEMU: arrastrar la barra arriba y abajo | párrafo 1 arriba; párrafo 40 y el pie abajo |
| QEMU: la pregunta larga en la conversación | entera (6 líneas) |
| `make hz-check`, todas las pruebas del anfitrión, `make WERROR=1` en las dos arquitecturas | `hz_recorrido`: todo bien (15 recorridos); anfitrión: 163 pruebas bien, ninguna falla; x86_64 y AArch64 compilan sin avisos |

Archivos: `src/ui/gui_panel.c`, `src/ui/gui_prompter.c`, `src/ui/gui_horizonte.c`. Marcas: `SOMA_495_PANEL_TEXTO`.
