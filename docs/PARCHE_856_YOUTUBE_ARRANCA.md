# Parche 856 — La aplicación de YouTube arranca

Marcador: `SOMA_856_YOUTUBE_ARRANCA`.

## Lo que se veía (ThinkPad, después de 851)

La página cargaba el esqueleto y en la consola salía:

    Error: Constructing ytd-app: Error: yd`function(f,y){this.iconManager=f;this.iconsToFetch=y}
    Error: yd`InjectionToken(ICON_WIZ_COMPONENT_TOKEN)
    TypeError: No se pueden leer propiedades de undefined (leyendo 'is')

Se reprodujo igual en el anfitrión, con la página y los scripts reales de YouTube (la versión ES5, la que YouTube sirve a
SOMA). Eran dos fallos del motor de JavaScript.

## 1. `new` con una función ligada perdía sus argumentos

El inyector de dependencias de YouTube crea cada servicio así:

    new (Function.prototype.bind.apply(Clase, [null].concat(dependencias)))

SOMA construía la clase sin los argumentos ligados, así que el servicio de red (`gl`) recibía `undefined`. Al fallar, la
función que da de alta los proveedores (entre ellos el de los iconos, `ICON_WIZ_COMPONENT_TOKEN`) se cortaba a medias, y de ahí
salían los demás errores. Ahora `construct_obj` antepone los argumentos ligados, también en cadenas de `bind`, y `new.target`
es la función de destino.

## 2. `arguments instanceof Array` daba `true`

El objeto `arguments` heredaba de `Array.prototype`. El `Ew()` de Closure (pasa algo iterable a array) devolvía `arguments`
tal cual. Luego `[nodo].concat(Ew(arguments))` metía el objeto entero como un solo argumento: los `querySelector` y
`appendChild` del DOM «sunny» de YouTube recibían `arguments` en vez del selector o del nodo. De ahí venían «split no es una
función» y «El valor no es un nodo del DOM». Ahora `arguments` hereda de `Object.prototype` y tiene su propio
`Symbol.iterator` (`Array.prototype.values`), como en V8.

Con los dos arreglos, la página de YouTube se ejecuta en el anfitrión sin ningún error en la consola.

## Otros cambios

- **Scripts muy grandes:** al ejecutar un script de varios MiB, el límite de 12 s sube 6 s por MiB (9,5 MiB: unos 69 s).
  En un portátil el módulo tarda unos 3 s; en QEMU, sin aceleración, más de 12 s. Los bucles sin fin se siguen cortando.
- **Pasarela de pruebas (`tools/web_gateway.py`):** cortaba cada recurso a 7 MiB sin avisar. El módulo de YouTube llegaba
  partido y daba errores de sintaxis distintos cada vez. Ahora el tope es 64 MiB, y cada petición trae el suyo.
- **Órdenes nuevas:** `navegador consola vuelca` (la consola de la página, a la consola serie) y
  `navegador consola ejecuta <js>`. Sirven para ver desde fuera por qué falla una página.
- Las líneas de la consola guardan 480 caracteres (antes 180: las trazas salían cortadas).

## Pruebas

`tests/test_web_js_188.c`: cinco casos nuevos para `new` con `bind` (con `apply`, con `this` ligado, con clases y
`new.target`, y cadenas de `bind`) y para `arguments` (no es un Array, `toString`, `length`, `concat`, su iterador y su
prototipo).
