# SOMA_1124_PUBLICAS - webs de la administración y encargos de todos los días

Noche del 25 al 26 de diciembre: se abren webs públicas españolas en SOMA y en Chrome, una al lado de otra, y se le dan al navegador autónomo encargos corrientes. Cada diferencia se busca hasta el fondo en el motor: no hay nada
hecho para una web en concreto.

## Que se vio y que era

| Donde | Que se veia | Que era |
|---|---|---|
| correos.es | «Error de configuración del widget» | `/^data:image\/webp;base64,(?:[A-Za-z0-9+/]{4})*…$/` sobre 60.000 letras: el emparejador se llama a sí mismo en cada vuelta, se quedaba sin pila y contestaba «no coincide» |
| aena.es | sin aviso de cookies ni la mitad de la página | un guion de la cabecera hace `head.innerHTML += '<div>'`. SOMA lee la página entera antes de ejecutar nada, así que ahí iban también los guiones de detrás, y uno puesto con `innerHTML` no se ejecuta |
| aena.es | iconos en blanco | la letra tiene un icono de 34.742 puntos; el tope era 32.768 y se tiraba la letra entera |
| mapa.gob.es | la foto grande, cortada | `.foto, _:-ms-lang(x) .foto { height: 350px }`: con un selector que no se entiende en la lista, la regla entera no vale |
| mapa.gob.es | marcos negros | `box-shadow: 0 1px 1px rgba(0,0,0,.05) 3px 5px rgba(0,0,0,.5)` (falta una coma) no es una sombra |
| miteco.gob.es | cinco botones en dos filas | un selector con once clases seguidas; cabían ocho |
| ine.es | el carrusel, a medio camino | coloca `scrollLeft` antes de tener su ancho. Un navegador vuelve a enganchar las cajas con `scroll-snap` cada vez que maqueta |
| ine.es | la felicitación, pequeña y con barra | un `<iframe>` escrito desde fuera, sin `<!doctype>`, se maqueta como las webs de antes, y `marginheight="0"` quita el margen de su `<body>` |
| cultura.gob.es, adif.es | el texto de los botones, arriba | un `<button>` con `min-height` dentro de una rejilla no se centraba |
| exteriores.gob.es | botones demasiado anchos | `min-width` de un `<input>` con `box-sizing: border-box` sumaba el relleno |
| trivago.es | corazones negros | dibujos con `color: transparent` |

De paso: `cssRules`, `insertRule` y `deleteRule` de las hojas de fuera (`<link>` e `@import`; de otro sitio, `SecurityError`), `scrollLeft = x` suave con `scroll-behavior: smooth`, `getComputedStyle` de `border` y compañía,
`column-rule`, `max-width` en %, y el alto de los renglones que solo llevan fotos en las webs antiguas y «casi normales» (XHTML Transitional): sin el hueco de 4 px debajo.

## Las expresiones regulares

`run()` sigue siendo el de siempre y el que trabaja casi siempre. Dos cambios:

- `(?:[…]{4})*`, `(?:\r\n)+`: si cada vuelta mide lo mismo y solo puede salir de una manera, se cuentan las vueltas y, si hace falta, se vuelve atrás de una en una. No gasta pila ni memoria. Cuatro millones de letras, al momento.
- Si aun así se acaba la pila, sigue `web_regex_pila.inc`: el mismo emparejador, con las continuaciones y los caminos por probar en memoria (como mucho unos 100 MB). Con `-DWRE_SOLO_PILA` se usa siempre: las 4000 expresiones
  de `test_regex_843` dan lo mismo que V8 con los dos.

## El navegador autonomo

- «Aceptar», «Aplicar» u «OK» justo detrás de dos o más opciones de ordenar o filtrar no pide permiso. Sí lo sigue pidiendo si cerca hay dinero, un envío, condiciones o un precio.
- Una conexión que se corta antes de contestar se intenta una vez más, al abrir una página y al guardar un archivo.

## Pruebas

Bloque 1124 de `tests/test_motor_web_959.py`: quince páginas comparadas con lo que da Chrome (`tests/web/1124/*.txt`) y dos por el color de sus puntos. `prueba_lista` en `tests/test_nav_agente_1024.c`.

## Lo que falta

- Los bordes `double`, `groove`, `ridge`, `inset` y `outset` se dibujan lisos.
- Dentro de un marco vacío que rellena la página no se puede medir (`getBoundingClientRect` da cero); su ancho y su alto, sí.
- **Toca archivos de `protected.txt`**, con el permiso del autor del 25-12: `src/apps/web_page.c`. <!-- SOMA_1130 -->
