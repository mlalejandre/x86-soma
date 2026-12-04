# Parche 507 · Cajones de la barra: red, reloj y ayuda

Petición del propietario: «Ajustes, calendario y ayuda deben ser cajones que se abren en la parte que corresponde a los iconos de
red, reloj y ayuda, de forma similar a como lo hacen apagar, etc.; deben estar pegados orgánicamente a la barra. El botón de la red
debe abrir directamente Redes en Ajustes, y no Apariencia como aparece ahora, y que aparezca como un cajón; después el usuario podrá
elegir otras páginas como hasta ahora.»

## Qué cambia

- **Icono de red** → Ajustes, abierto por **Redes**, como cajón: cuelga de la barra justo debajo del icono (sin salirse de la
  pantalla) y su título es del color de la barra, como si la barra se alargase. En la unión tiene las dos curvas hacia dentro del
  503 y las esquinas de abajo son redondas. Crece desde la barra en 200 ms, con el contenido saliendo de debajo de ella. Desde ahí
  se va a Apariencia, Iconos o cualquier otra página como siempre.
- **Reloj** → el Calendario, también como cajón, debajo del reloj.
- **«?»** → la ayuda de Horizonte como cajón bajo la «?» (antes, una tarjeta en el centro con la pantalla oscurecida). F1 y
  `escritorio ayuda` la abren igual.
- **Recogerlo**: otro clic en su icono, un clic fuera (en el escritorio, en otra ventana o en otro icono de la barra), Esc o
  la ×. Vuelve a meterse en la barra en 150 ms. Abrir otro cajón recoge el que hubiera.
- **Despegarlo**: si se arrastra su título, se despega de la barra y queda como una ventana más. Maximizarla también la despega.
- Con un cajón abierto no salen los rótulos de la barra, que lo tapaban.
- Con la barra abajo, los cajones cuelgan hacia arriba.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, clic en el icono de red (6 capturas) | Ajustes sale de debajo de la barra, pegado a ella bajo el icono, abierto en Redes |
| QEMU, clic en el escritorio | el cajón se recoge y el escritorio queda limpio |
| QEMU, clic en el reloj | el Calendario como cajón bajo el reloj |
| QEMU, clic en la «?» con el Calendario abierto | se recoge el Calendario y sale la ayuda como cajón bajo la «?» |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint): 14 bien, ninguna falla |

Archivos: `src/ui/gui_cajon.c` (nuevo), `src/ui/gui.c`, `src/ui/gui_ventanas.c`, `src/ui/gui_fotograma.c`,
`src/ui/gui_horizonte.c`, `src/ui/gui_minimizar.c`, `src/apps/settings.c`, `src/apps/settings.h`. Marcas: `SOMA_507_CAJONES`.
