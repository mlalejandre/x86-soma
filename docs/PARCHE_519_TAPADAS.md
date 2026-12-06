# Parche 519 — Las ventanas tapadas no se pintan

<!-- SOMA_519_TAPADAS -->

Segundo arreglo de la caza de fallos (punto 2 del plan): con muchas ventanas abiertas, cada recomposición del escritorio pintaba
**todas** las ventanas enteras, también lo que tapan las de encima.

## Qué cambia

- **Tapada del todo** por las de encima: no se pinta (solo su sombra, que puede asomar). Sus tick siguen, como las tapadas en una
  pila de pestañas.
- **Tapada a medias**: se calcula lo que se ve (la ventana menos las de encima; las esquinas redondeadas de las de encima no cuentan
  como tapa, porque dejan ver lo de debajo) y se pinta solo dentro de la caja de esa parte.
  - Para eso, el recorte de la pantalla tiene ahora un **límite exterior** (`fb_clip_limite`): ningún recorte que pida la aplicación,
    ni el «sin recorte», sale de él. Así vale para todas las aplicaciones sin tocar ninguna.
  - Si una aplicación se cae dibujando, el rescate quita el límite.
- Las aplicaciones que avisan cuando cambian (Wikipedia, monitor, correo, hoja, documentos, calculadora...) se siguen pintando
  enteras cuando hace falta, para guardar su copia y reutilizarla mientras no cambien (si no, tapadas a medias se repintarían en
  cada fotograma).
- Sin efecto con transparencia de ventanas (< 100 %) ni con un cajón abierto.
- `escritorio tapadas off|on` lo desactiva o lo activa (para comparar).
- `escritorio latencia` dice cuántas ventanas se pintaron enteras, recortadas o nada.

## Medidas (QEMU, 1920×1080, 13 aplicaciones abiertas, la misma sesión con `escritorio tapadas on` y `off`; con el 518 puesto)

| | sin el arreglo (`off`) | con el arreglo (`on`) |
|---|---|---|
| Fotograma entero | 55,3 ms | 45,8 ms |
| Marcos y títulos | 18,6 ms | 14,4 ms |
| Contenido de las ventanas | 31,7 ms | 26,3 ms |
| Vueltas del escritorio de 100 ms o más (en 10 s) | 6 | 0 |
| La más lenta | 128 ms | 96 ms |

Junto con el 518, con muchas ventanas el fotograma pasa de unos 105 ms a 46.

## Pruebas

| Prueba | Resultado |
|---|---|
| En QEMU, 13 aplicaciones: traer al frente una ventana tapada a medias (desde la barra y con un clic), arrastrarla por encima de las demás | se pinta entera y bien, sin restos |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, zim, paint, correo, partitura, unidades, fuentes): 24 bien, ninguna falla |

No probado en el ThinkPad.
