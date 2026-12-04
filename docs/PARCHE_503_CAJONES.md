# Parche 503 · Menús que brotan de la barra (al estilo de Caelestia)

Petición del propietario: «fíjate en el diseño de este aspecto de Linux llamado Caelestia; me interesa solamente el estilo fluido
en el que aparecen los menús, como si fuese un continuo de la barra, y me gustaría que lo implementases en mi sistema».

## Qué es ese estilo

En Caelestia (un escritorio para Hyprland hecho con Quickshell) los menús no son cajas flotantes con borde y sombra: son
**«cajones» del mismo color que la barra que salen de ella**. Donde el cajón se une a la barra, las esquinas se curvan **hacia
dentro** (como si la barra se estirase y el hueco se redondease) y las esquinas de fuera son redondas; al abrirse, el cajón
**crece desde la barra** y al cerrarse vuelve a meterse en ella. El conjunto se ve como una sola pieza.

## Qué cambia en SOMA

- **Menús de la barra**: el de apagar (⏻), el del clic derecho en una ficha o en SOMA y **Todo lo abierto** se dibujan como
  cajones: color de la barra, sin borde, pegados a ella (antes, 8 px por debajo o centrados en la pantalla), con las dos curvas
  hacia dentro en la unión y las esquinas de fuera redondeadas (16 px).
- **Animación**: al abrir, el cajón crece desde la barra en 180 ms frenando al final y su contenido aparece con él (se va
  descubriendo); al cerrar, se recoge en 135 ms. Va por tiempo (con la máquina cargada hay menos pasos, pero dura lo mismo).
  Con la barra abajo, los cajones crecen hacia arriba.
- **El panel de SOMA** (tecla Windows) es también un cajón: del color de la barra, sin la línea del borde, con la esquina de
  fuera redondeada y la unión con la barra curvada hacia dentro; entra deslizándose como desde el 498 y la curva viaja con él.
- Con un menú abierto ya no queda encima el rótulo de lo que había bajo el ratón.
- `escritorio movimiento off` (498) también quita esta animación (los cajones salen ya abiertos, con la misma forma).
- Con el tema claro (502), barra y cajones pasan juntos a claro: siguen siendo una pieza.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, clic en ⏻ con ráfaga de capturas | el cajón sale de la barra creciendo por pasos, con las curvas de la unión desde el principio |
| QEMU, clic derecho en la ficha de la Calculadora | el menú pegado a la barra, curvas hacia dentro a ambos lados, sin el rótulo encima |
| QEMU, panel de SOMA | del color de la barra, unido a ella con la curva, esquina de fuera redondeada |
| QEMU, `escritorio barra abajo`: ⏻ y panel | el cajón crece hacia arriba; el panel, con la esquina de arriba redondeada |
| `make hz-check`, todas las pruebas del anfitrión, `make WERROR=1` en las dos arquitecturas | `hz_recorrido`: todo bien (15 recorridos); pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint: 14 grupos) bien, ninguna falla; x86_64 y AArch64 compilan sin avisos. La batería completa del anfitrión se pasa sobre todo junto en el 504 |

Archivos: `src/ui/gui_horizonte.c`, `src/ui/gui_panel.c`. Marcas: `SOMA_503_CAJONES`.
