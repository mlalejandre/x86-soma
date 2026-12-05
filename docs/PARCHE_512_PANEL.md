# Parche 512 · El panel de SOMA: la lista se desplaza siempre, botón SOMA a su medida y la VPN a la vista

Peticiones del propietario:
- «En el panel de SOMA, en mi ThinkPad, cuando digo que muestre todas las aplicaciones no puedo hacer scroll hacia arriba o hacia
  abajo de ningún modo.»
- «El botón que abre el panel, donde pone "SOMA libre", es demasiado ancho: desde "libre" hasta el final del botón queda un
  recorrido antiestético.»
- «No veo la aplicación VPN en ninguno de los apartados de aplicaciones.»

## Qué cambia

- **La lista del panel se puede arrastrar** (Todas las aplicaciones, cada categoría y lo encontrado al escribir):
  - con la **barra de la derecha**, ahora más ancha y visible, y con una zona de 16 px para atinar con el dedo;
  - con la **propia lista**, como en un móvil: se pulsa, se mueve arriba o abajo y la lista sigue al dedo. Si al soltar no se
    ha movido, es el clic de siempre y abre la aplicación.

  Antes solo había la rueda (o el desplazamiento a dos dedos del trackpad) y las flechas del teclado. Con el trackpad en modo
  relativo, que no manda desplazamiento, no había forma de llegar a lo de abajo. La rueda ya no deja pasarse del final.
- **El botón SOMA mide lo que dice**: «SOMA libre» ya no reserva el sitio de «componiendo en Partituras». Cuando SOMA trabaja, el
  botón crece lo justo y las fichas se corren un poco.
- **La VPN** estaba en «El equipo», al final de una lista que no se podía desplazar. Ahora además sale en «Internet», igual que
  SSH.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, panel > Todas las aplicaciones: pulsar en la lista y arrastrar hacia arriba | la lista sube (de «Hablar con SOMA» a «Programar» arriba); no se abre nada |
| QEMU, arrastrar la barra de la derecha hacia abajo | la lista baja hasta «Primeros pasos»; se ven VPN, Juegos, Calculadora |
| QEMU, rueda hacia abajo | baja dos filas por muesca, sin pasarse del final |
| QEMU, la barra en reposo | «SOMA libre» con 13 px de margen tras «libre» (antes, unos 45 px vacíos) |
| `test_hz_catalogo_472`, `test_hz_inventario_468`, `test_hz_geom_471` y el resto de `hz_` | bien |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint, correo, partitura): 20 bien, ninguna falla |

Archivos: `src/ui/gui_panel.c`, `src/ui/gui_horizonte.c`, `src/ui/horizonte_catalogo.h`. Marcas: `SOMA_512_PANEL`.
