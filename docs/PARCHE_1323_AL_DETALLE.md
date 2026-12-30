# Parche 1323: lo que salió al comparar treinta webs con Chrome, una al lado de otra

<!-- SOMA_1323_AL_DETALLE -->

Va encima del 1322. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Con los parches anteriores puestos se han abierto treinta webs de verdad en SOMA y en Chrome y se han comparado las capturas. La mayoría salen iguales. Esto es lo que no.

## Una página podía quedarse parada para siempre

Al leer JavaScript, un paréntesis puede ser el principio de una función flecha: se probaba, y si no lo era se volvía a leer. Con `(a=(b=(c=(d=...` **el tiempo se doblaba en cada nivel**: con treinta, no acababa nunca. Spotify se quedaba así unas veces sí y otras no, según el guion que le mandaran. Ahora se apunta qué paréntesis ya se sabe que no son una flecha. Venía de antiguo.

## Hojas de estilo

- **Variables que se piden a sí mismas** (`--x: var(--x, 9px)`, o dos en círculo) no valen nada, y lo de detrás de la coma no las salva. Se cogía ese valor: los iconos de microsoft.com salían corridos.
- **Una variable que usa otra** la busca desde el elemento que la declara. Con `:root{--boton: var(--color)}`, cambiar `--color` más abajo cambiaba también `--boton`.
- **`round()`, `mod()`, y `max()` o `min()` dentro de una cuenta, con porcentajes**: se calculaban como si el contenedor midiera 800 puntos. Ahora, con lo que mide de verdad: `round(12% - 1rem, 1px)` (los círculos de lidl.es salían a la mitad de su tamaño), `calc(100% - max(10%, 20px) * 2)`.
- **Cristal** (`backdrop-filter`): solo ve lo que tiene debajo. Un botón de cristal cogía el blanco del botón de al lado (GitHub).

## Colocar

- **No se parte una palabra por medio punto** («informació-n», en el SEPE).
- **Un `<button>` con `all: unset`** sigue siendo una caja y respeta su tamaño (los puntos de los carruseles); uno vacío se apoya donde Chrome.
- **El texto de una opción** de un desplegable, sin los blancos y saltos de línea que lleve alrededor: salía corrido a la derecha o no salía.

## JavaScript

- `Object.getOwnPropertyDescriptor` de los índices de un `String`, un `Uint8Array`, `arguments` o una lista del documento: daba `undefined`, y con eso se caía una biblioteca de accesibilidad que usan webs de la Administración.
- `function* yield(){}` fuera del modo estricto vuelve a valer (lo quitó el 1318).

## Pruebas

`tests/web/1323/`: 140 casos con lo que da Chrome, y 34 puntos de cristal. test262 rápido y ASan, sin novedad.

## Sin tocar

- Las webs que piden demostrar que se es una persona (Decathlon, MediaMarkt, PcComponentes, Idealista, Stack Overflow, New York Times) se quedan en esa pantalla en las dos: no se han probado.
- La letra de una página que no dice ninguna es de palo seco y en Chrome lleva remates (se nota en el aviso de The Guardian). Es una decisión pendiente del autor, apuntada en `NAVEGADOR_SIGUE.md`.
- La pestaña de accesibilidad del SEPE usa `writing-mode` vertical, que no está hecho.

## Archivos protegidos

Ninguno.
