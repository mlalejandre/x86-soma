# Parche 930: la Grabadora con el cuadro de abrir y guardar, que ahora se mueve (SOMA_930_GRABADORA)

Petición: «cambiar la forma en la que la grabadora accede o guarda los archivos usando el nuevo selector para guardar y cargar
unificado; además, mejorar ese selector para que pueda moverse y no permanezca fijo».

## Lo que se ve

- **Guardar** (botón, tecla S) abre el cuadro común (926) en modo guardar: empieza en la carpeta Audio y propone el siguiente
  nombre libre («grab_3.wav»). Se puede cambiar el nombre o la carpeta (Mi unidad o un USB). Antes se guardaba siempre con un
  nombre automático, sin preguntar.
- **Abrir** (botón nuevo en la cabecera de la lista, tecla O o Ctrl+O) abre cualquier `.wav` de Mi unidad o de un USB; antes solo
  se podía abrir lo que salía en la lista. La ayuda de abajo lo dice («O abrir»).
- Con el cuadro abierto, Esc lo cierra a él (no aparta la ventana).
- **El cuadro se mueve**: en todas las aplicaciones que lo usan (Bloc de notas, Documento, Hoja, Partituras, Modelado 3D,
  Compresor, VPN y la Grabadora), pulsar en su cabecera y arrastrar lo lleva a otro sitio. No se sale de su ventana: es de esa
  ventana y la tapa.

## Cómo está hecho

- `micrec_save(ruta, ...)`: si la ruta es de la zona del usuario (`acceso_ruta_ok`), guarda ahí; si no, el nombre automático
  de siempre. `recorder.c` abre el cuadro (`sel_abre_rec`), recoge lo elegido (`sel_fin_rec`) y le pasa el ratón
  (`recorder_mouse`, llamado por el escritorio con los movimientos).
- `selector_arrastra(s, mx, my, held)`: el clic en la cabecera apunta dónde se pulsó; mientras el botón sigue pulsado, el cuadro
  se desplaza lo mismo que el ratón; al soltar se queda. `selector_dibuja` lo mantiene dentro de la ventana.
- `selector_gen()`: un contador que sube con cada cambio de un cuadro. Las ventanas que el escritorio guarda en copia y solo
  repinta cuando cambia su «versión» (gui_fotograma) lo suman a ella mientras su cuadro está abierto. En la Grabadora faltaba y
  el cuadro no aparecía al abrirlo.

## Prueba

`tests/test_grabadora_930.py` (38 comprobaciones). En QEMU: el cuadro del Bloc de notas sigue al ratón por la cabecera; en la
Grabadora, «Abrir» muestra el cuadro en la carpeta Audio.

## Arreglo del 929

El 929 llamaba a `fb_arranque_tick()` al principio de cada vuelta del escritorio, antes de la medida de la vuelta; las pruebas
`test_resto_811`, `test_ceder_812` y `test_raton_primero_816` buscan ese principio tal cual y fallaban. La llamada pasa a ir
justo después de la medida y del aviso de vida (816): el fundido sale igual.
