# Parche 855 — Tu colección: se desplaza entera y quitar no para el sistema

Marcador: `SOMA_855_DUPLICADOS_FLUIDOS`.

## Lo que pasaba (en el ThinkPad, con unas 2000 ROM repetidas)

- **No se podía bajar por la lista.** Solo se desplazaba la lista, en el hueco que dejaban debajo la cabecera, la sección de
  exportar (854) y el botón Quitar. En una ventana baja ese hueco era casi nada, no había barra y las teclas no hacían nada.
- **Quitar 2000 ROM bloqueaba el sistema.** Se movían a la Papelera o se borraban todas seguidas desde la propia ventana. En un
  pendrive eso son minutos con la ventana sin pintar ni atender al ratón, así que el sistema la cerraba a los 10 s.

## Qué cambia

- Se desplaza **la página entera**: con la rueda, con una barra que se arrastra (pulsando fuera del tirador avanza una página) y
  con el teclado (flechas, RePág, AvPág, espacio, Inicio y Fin). «Volver» se queda arriba fijo, y también «Quitar N ROM
  repetidas» en cuanto el botón de la página sale de la vista. Al pulsarlo, la página sube hasta la pregunta.
- Los juegos repetidos salen **por orden alfabético** (antes iban en el orden de su huella y parecían desordenados).
- **Quitar va en un hilo**: la ventana copia la lista de las que sobran. El hilo las mueve a la Papelera (Mi unidad) o las borra
  (pendrive) una a una y cede la CPU cada 8. Al acabar, la ventana saca de la Juegoteca las que ya no están y guarda la lista
  una sola vez. Mientras tanto se ve «Quitando N de M ROM…» con su barra y «Cancelar». Cancelar o salir de la página para
  donde iba: las ya quitadas quedan quitadas y el resto se queda.
- La orden `megadrive juegoteca duplicados quita` hace lo mismo, sin hilo (la orden espera).

## Pruebas

`tests/test_mdapp_372.c`: 300 juegos con dos ROM cada uno. Comprueba que se ven los primeros, que la rueda llega al final, que
Inicio, AvPág y Fin funcionan, que hay barra, que Quitar sigue a mano abajo del todo y al pulsarlo se ve la pregunta, y que se
quitan las 300 (a la Papelera) quedándose la de Europa. Captura: `855_duplicados_final`.
