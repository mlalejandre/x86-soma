# Parche 498 · Las ventanas se deslizan (y el destello ya no se queda atrás)

Petición del propietario: «cuando SOMA está trabajando en una aplicación, por ejemplo dibujando, al volver a abrir el menú
principal de SOMA se produce un bug visual al apartar la ventana que está trabajando. Hay que solucionarlo junto con un
desplazamiento visual de las ventanas: no que en un fotograma estén en un sitio y al siguiente en otro, esto despista al usuario;
lo mismo para recolocarlas».

## Qué pasaba

1. **Saltos.** Al abrir el panel (tecla Windows) las ventanas se apartaban de golpe, en un fotograma, mientras el panel entraba en
   cinco pasos; al cerrarlo volvían de golpe. Maximizar, restaurar, poner en columna o soltar en una columna, y deshacer, también
   cambiaban la ventana de sitio de un fotograma al siguiente.
2. **El destello del borde se quedaba atrás.** Una ventana cuyo programa trabaja (la IA de Documento u Hoja, Partituras tocando,
   el Navegador cargando, la Calculadora calculando…) lleva un destello que recorre su borde. Lo coloca el bucle del escritorio; con
   el panel abierto ese bucle no corre, así que el destello seguía dando vueltas **donde estaba la ventana antes de apartarse**, y
   además por encima del panel. Ese es el «bug visual al apartar la ventana que está trabajando».
3. Con la máquina cargada (SOMA trabajando), la entrada del panel, hecha con esperas fijas, se alargaba y daba tirones.

## Qué cambia

- **El panel y las ventanas se mueven a la vez**: al abrir, el escritorio se estrecha hacia la derecha al mismo ritmo al que entra
  el panel (170 ms, frenando al final); al cerrar, se ensancha mientras el panel sale. Se anima con una copia del escritorio
  escalada (no se repinta ninguna aplicación en cada paso) y al final se pinta de verdad. Va **por tiempo**: con la máquina
  cargada hay menos pasos, pero dura lo mismo y no da tirones.
- **Recolocar se desliza**: maximizar y restaurar (botón o doble clic en el título), poner en una columna (menú, panel o soltar
  arrastrando), sacar de la columna y deshacer llevan la ventana desde donde estaba hasta el nuevo sitio en 160 ms.
- **El destello sigue a la ventana**: con el panel abierto se recoloca en cada vuelta (donde está la ventana apartada) y nunca se
  pinta encima del panel; mientras algo se anima, se apaga y vuelve después.
- `escritorio movimiento off` quita las animaciones (las ventanas vuelven a saltar); `escritorio movimiento on` las pone.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, ráfagas de capturas cada ~10 ms al abrir y cerrar el panel con la Calculadora abierta | el panel entra y sale por pasos y la ventana se desplaza a la vez (antes: un salto en un fotograma) |
| QEMU, doble clic en el título (maximizar y restaurar) | pasos intermedios con la ventana entre el sitio viejo y el nuevo; la barra y su ficha no parpadean |
| QEMU, panel abierto mientras SOMA dibuja en Paint | sin saltos ni restos; Paint vuelve a su sitio al cerrar |
| `make hz-check`, todas las pruebas del anfitrión, `make WERROR=1` en las dos arquitecturas | `hz_recorrido`: todo bien (15 recorridos); pruebas del anfitrión relacionadas (14 grupos: rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint) bien, ninguna falla; x86_64 y AArch64 compilan sin avisos. La batería completa del anfitrión se pasa sobre todo junto en el 504 |

En QEMU sin aceleración cada paso tarda decenas de milisegundos, así que se ven pocos pasos; en un equipo real son muchos más
(la animación va por tiempo).

Archivos: `src/ui/gui_panel.c`, `src/ui/gui_horizonte.c`, `src/ui/gui_borde.c`, `src/ui/gui.c`, `src/agent/shell_apps.c`.
Marcas: `SOMA_498_MOVIMIENTO`.
