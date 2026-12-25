# SOMA_1107_GRUPOS - mapas que salian en blanco, logotipos recortados e iconos que se montaban

Hallado con encargos de verdad en OpenStreetMap (una ruta entre dos ciudades).

- **`mix-blend-mode` se queda en su grupo**: una pieza que se mezcla con lo de debajo solo lo hace con lo que hay en su mismo contexto de apilado, y lo que tenga detras el grupo
  no cuenta. Los mapas hechos con Leaflet (OpenStreetMap y miles de webs mas) mezclan sus cuadros asi: al mezclarlos con el fondo de la pagina, el mapa entero salia en blanco.
- **SVG con ancho y alto pero sin `viewBox`**: se escala a su sitio como cualquier imagen. Antes se pintaba a tamano natural y se veia solo una esquina.
- **Letras de iconos ya medidas**: al reutilizar la medida de un icono se elige tambien su letra. Salian de 3 puntos en vez de 20 y descolocaban las cabeceras.

## Pruebas

- `tests/test_motor_web_959.py`, apartado 1107, con `tests/web/grupos_1107.html` e `icono_1107.ttf` (una letra hecha para la prueba): 219 comprobaciones, 0 fallos.
- Ocho combinaciones de mezcla, iguales que en Chrome.
- El mapa de OpenStreetMap con la ruta dibujada, dentro de SOMA.
