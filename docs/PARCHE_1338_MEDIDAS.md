# Parche 1338: con zoom, los scripts miden y colocan bien

<!-- SOMA_1338_MEDIDAS -->

Va encima del 1337. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Era lo último que quedaba apuntado de la pinza, y venía de antes: pasaba igual con Ctrl +.

## Qué pasaba

El motor coloca la página en puntos de pantalla, con el zoom ya puesto. Un script escribe en píxeles de la página, pero cuando preguntaba una medida se le contestaba en puntos. Al 200 %, un carrusel preguntaba cuánto medía, le decían 1200 en vez de 600, repartía 1200 entre sus tarjetas y cada una salía el doble de ancha.

Lo mismo con los menús que se abren debajo de su botón, las ventanas emergentes, los deslizadores, las gráficas y las páginas que cargan más al llegar al final.

## Qué hace ahora

Todo lo que un script pregunta se le contesta en píxeles de la página, y todo lo que manda se convierte al revés: cajas, desplazamientos, `getComputedStyle`, dónde está el ratón, qué hay bajo un punto, la selección de texto, los dibujos SVG y los observadores. **Con cualquier zoom, un script ve lo mismo que sin él.**

- **Con Ctrl +**, la ventana mide menos píxeles (`innerWidth` baja y se avisa con `resize`), como en Chrome.
- **Con la pinza**, el script no nota nada: ni cambia `innerWidth` ni hay `resize`, y una cabecera fija sigue en el 0 aunque se haya quedado atrás. También como en Chrome.
- **`visualViewport`** dice la verdad: cuánto se ha ampliado y qué trozo se ve. Antes decía siempre 1.

## De paso

- **`letter-spacing` en píxeles no crecía** con el zoom entre el 100 y el 199 %, y a partir de ahí iba a saltos.
- **Las listas y cajas con desplazamiento propio** se quedaban en otro sitio al cambiar el zoom. Ahora siguen por donde iban.
- Un dibujo SVG con la anchura en porcentaje, dentro de algo que se ajusta a su contenido, no crecía (se le escapó al 1336).

## Medido

Se ha volcado todo lo que un script puede medir en las páginas de `tests/web` (unas 650.000 medidas), al 100 % y con zoom, y se ha comparado:

- **Al 200 %** solo cambia lo que ya cambiaba por el redondeo de las letras, una página hecha para que el texto quepa justo y una animación que no se para.
- **Al 172 %** se suman algunas más de texto muy ajustado, que se parte por otro sitio.
- En un elemento con de todo, las **982 propiedades** de `getComputedStyle` salen iguales al 172 y al 200 %.

Con las 16 webs grabadas (`tools/banco_web/pinza.py`):

| | 1336 | 1338 |
|---|---|---|
| Distintas al ampliar | 1 (elmundo) | 0 |
| elmundo (el carrusel de juegos) | 7 % | 0,6 % |

## Por dentro

- `src/apps/web_medida.inc`: las funciones `jh_*`, que son las que contestan a los scripts. Sin zoom pasan todo tal cual. El resto del motor sigue en puntos y no tiene que saber nada.
- `wc_a_css` y `wc_de_css` (`web_css.c`): la conversión. Deshace justo el redondeo de la ida, así que un número entero que pone un script lo vuelve a leer igual.
- `lv_de`: dónde empieza la ventana de colocar del 1335, que para un script es «la ventana».
- `rodado_zoom`: lo desplazado dentro de cada caja va con el zoom.
- En el banco, `-B 150` es Ctrl + y `-C 1` hace que los scripts lean puntos de pantalla, para poder medir lo que hay de verdad. Las pruebas del 1334 al 1337 lo usan.

## Lo que queda

- `devicePixelRatio` sigue siendo 1 con Ctrl + (en Chrome sube). Las gráficas dibujadas en un lienzo salen algo borrosas al ampliar.
- `getComputedStyle` contesta los degradados, los fondos y los filtros como se escribieron, y `flex-basis` con cuentas que mezclan porcentajes sale mal, con zoom y sin él. Venía de antes.
- Las medidas van en números enteros; Chrome da decimales.

## Pruebas

- `tests/test_motor_web_959.py 1338` (`tests/web/1338`): un carrusel, un menú, un lienzo, una caja con desplazamiento, el final de la página, los observadores y el ratón, sin zoom, con la pinza al 172 y 200 % y con Ctrl + y Ctrl −; `getComputedStyle` entero; y `visualViewport`. El test entero: 576 bien, 0 mal. También con ASan.
- `tests/prueba_pinza_1334.py` y `tests/prueba_ancla_1337.py`, en QEMU, siguen bien (ahora leen `visualViewport`).

## Archivos protegidos

`src/apps/web_page.c` (conectar las funciones nuevas, el cuadro y el cambio de zoom). El autor dio permiso el 30 de diciembre de 2026.
