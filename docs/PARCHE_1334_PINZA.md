# Parche 1334: ampliar y reducir la web con dos dedos en la pantalla táctil

<!-- SOMA_1334_PINZA -->

Va encima del 1333. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Pedido por el autor: en la pantalla táctil, separar dos dedos amplía la web y juntarlos la reduce, como en una tableta, para acercarse a una parte de la página.

## Cómo se usa

- **Separar dos dedos** sobre la página la amplía, hasta el 500 %. **Juntarlos** la reduce, hasta el 100 %.
- Lo que hay entre los dedos se queda entre ellos. Si los dedos se mueven a la vez, la página va con ellos.
- Ampliada, la página es más ancha que la ventana: **un dedo la recorre también de lado**.
- La página no se recoloca: los renglones son los mismos, solo más grandes. El texto se vuelve a dibujar a su tamaño nuevo, así que sale nítido.
- **Ctrl 0** la devuelve al 100 %. Ir a otra página o cambiar de pestaña, también.
- En la barra de estado, a la derecha, sale el tanto por ciento.
- Tocar con dos dedos sigue siendo el clic derecho, y dos dedos arriba y abajo siguen desplazando.

No cambia el zoom de siempre (Ctrl +, Ctrl − y Ctrl con la rueda), que sí recoloca la página. Los dos se pueden usar a la vez.

Solo funciona con el motor en su proceso aislado, que es lo normal (como el zoom).

## Cómo va por dentro

**El gesto** (`src/core/tactil.c`). Con dos dedos puestos se mide lo que los separa. Es una pinza cuando eso cambia 16 px y más de lo que se han movido los dos juntos; si a la vez se llevan la página, cuando cambia 32 px y al menos la mitad de lo que se han movido. Por debajo de eso es el temblor de un toque o de un desplazamiento. Desde que se reconoce, la ampliación empieza en lo que había: no hay salto. Un gesto que ya ha desplazado no se convierte en pinza.

**Mientras los dedos se mueven**, la ventana estira el último fotograma que tiene (`web_r3_blit_pinza` en `web_r3.c`), así que la página sigue a los dedos en cada cuadro aunque la web sea pesada. A la vez se le pide al motor la página a la ampliación nueva, de una en una: cuando acaba con una, se le pide la siguiente. Al soltar se redondea al tanto por ciento y se le pide la definitiva.

**El motor** (`wp_zoom` en `web_page.c`) coloca la página en una ventana tantas veces más grande como la ampliación, con todas las medidas multiplicadas. Por eso no cambia ningún renglón. Las consultas de medios (`@media`) no notan nada, y la página sigue viendo la ventana de verdad en `innerWidth` e `innerHeight`, sin aviso de cambio de tamaño, como en una tableta.

La orden `W3C_ZOOM` lleva ahora la pinza y a dónde va el desplazamiento. El estado del proceso dice con qué ampliación está pintado cada fotograma y el ancho de la página, que antes no se sabía fuera del motor.

## Lo que queda

- **Lo que la página deja fijo en la ventana** (una cabecera, un aviso) se amplía pegado a la esquina de arriba a la izquierda, así que con mucha ampliación tapa más pantalla. En una tableta se queda atrás al moverse por la página. Arreglado en el [1335](PARCHE_1335_FIJOS.md).
- **Los scripts que colocan cosas con medidas en píxeles** se equivocan con la página ampliada, porque leen las medidas en puntos de pantalla. Ya pasaba con Ctrl +. Arreglarlo es dar a los scripts todas las medidas en píxeles de la página.
- Al recorrer de lado una página ampliada puede verse un instante una franja en blanco en el borde, hasta que llega el fotograma nuevo. Al reducir pasa lo mismo en los bordes mientras los dedos se mueven.
- Las demás aplicaciones (el visor de imágenes, el PDF) no hacen caso de la pinza. El aviso ya les llega al escritorio (`gui_tactil_pinza`).
- No hay doble toque para ampliar.

## Pruebas

- `tests/test_tactil_617.c`: la pinza al separar y al juntar, en diagonal, tras desplazar con un dedo; y que dos dedos que bajan con la separación bailando siguen desplazando.
- `tests/test_motor_web_959.py 1334` (`tests/web/1334`): a 200, 350 y 500 % todo mide lo mismo por el factor, el punto de los dedos no se mueve, las consultas de medios y la ventana que ve la página no cambian, y ampliar y volver deja la página igual. También con ASan.
- `tests/prueba_pinza_1334.py`: el navegador de verdad en QEMU. La pinza se hace con la orden nueva **`tactil pinza X Y DE A [pasos [dx dy]]`**, que manda los mismos fotogramas que mandaría la pantalla, y **`tactil dedo X0 Y0 X1 Y1`** arrastra un dedo. Comprueba en la pantalla que una marca roja se queda bajo los dedos y crece lo que toca: ampliar, volver, ampliar llevándose la página, recorrerla de lado, el tope del 500 %, otra página y Ctrl 0.
- Con ASan, tres webs grabadas (elmundo, xataka, aemet) por quince ampliaciones seguidas: sin errores, y de vuelta al 100 % la página mide lo mismo que antes. La memoria no crece.

**No se ha probado con una pantalla táctil de verdad**: en QEMU no hay. En el T480s hay que mirar sobre todo que el gesto se reconoce bien con dedos reales (que un desplazamiento con dos dedos no se convierte en pinza, y al revés). Si falla, `tactil` dice cuántas pinzas lleva contadas.

## Archivos protegidos

`src/apps/web_page.c` (la ampliación y la ventana de colocar), `src/user/websvc.c` (la orden y lo que publica), `src/core/web_r3_abi.h` (tres campos al final del estado y los argumentos de `W3C_ZOOM`), `src/arch/x86_64/web_r3.c` y `web_r3.h` (el fotograma estirado) y `src/agent/shell.c` (una línea de ayuda de `tactil`). El autor dio permiso el 30 de diciembre de 2026.
