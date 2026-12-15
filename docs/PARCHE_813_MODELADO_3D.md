# Parche 813 — Modelado 3D: una aplicación de diseño 3D con IA (como Blender, sencilla)

Marca: `SOMA_813_MODELADO_3D`.

## Qué es

**Modelado 3D** es una aplicación nueva, en Inicio › Crear (también se encuentra escribiendo «3d», «blender» o «modelar»). Sirve
para construir objetos y escenas con piezas sencillas, verlos en 3D y exportarlos a Blender o a una impresora 3D. Como en el resto
de aplicaciones con IA (Partituras, Presentaciones, la Hoja), se le puede pedir en castellano lo que se quiere construir o cambiar.

## Cómo se usa

- **Arriba**, el archivo (Nuevo, Abrir, Guardar, Exportar OBJ, Exportar STL) y las piezas que se pueden añadir: cubo, esfera,
  cilindro, cono, plano, toro y pirámide. Cada pieza nueva nace en el suelo, donde se está mirando, y queda elegida.
- **En medio**, la vista 3D:
  - arrastrar en vacío gira la vista y Mayús+arrastrar la desplaza;
  - la rueda acerca y aleja;
  - un clic elige la pieza que hay debajo, que se marca con un contorno naranja (como en Blender);
  - arrastrar la pieza elegida la mueve por el suelo, y con Mayús la sube o la baja;
  - arriba a la izquierda están las vistas (Frente, Lado, Arriba, Perspectiva), Encuadrar y Alambre/Sólido; en la esquina, los
    ejes X (rojo), Y (verde) y Z (azul);
  - en el suelo hay una rejilla cada metro (de cerca, cada 10 cm), con los ejes X e Y.
- **A la derecha**, la lista de piezas y, de la elegida:
  - su nombre (se puede cambiar);
  - posición, giro y medidas, con − y + (Mayús: paso fino);
  - su color, de una paleta de 16;
  - «Al suelo», «Duplicar» y «Borrar».
- **Abajo**, la barra:
  - si lo escrito es una pieza («cubo caja tam=1,1,0.5 color=rojo»), un cambio a una pieza que ya existe
    («caja color=azul pos=2,0,0.25») o «borra caja», se hace al momento, sin IA;
  - si es una petición («una mesa de comedor con cuatro sillas», «pon la lámpara más alta», «añade una estantería detrás»), se la
    pasa a la IA junto con la escena que hay. La IA trabaja en su hilo: la ventana no se para, el borde se anima, la barra dice en
    qué fase está (diseñando, comprobando las piezas, corrigiendo) y los segundos, y la barra de SOMA dice «diseñando en
    Modelado 3D».
- **Teclado**:

  | Tecla | Qué hace |
  |---|---|
  | Flechas | mueven la pieza elegida 10 cm (con Mayús, 1 cm); sin pieza elegida, giran la vista |
  | `+` y `-` | suben y bajan la pieza (sin pieza elegida, acercan y alejan) |
  | `R` | gira la pieza 15° en planta |
  | `G` | la apoya en el suelo |
  | Supr | borra la pieza |
  | Tab | pasa a la siguiente pieza |
  | `1`, `3`, `7` y `0` | vistas de frente, de lado, desde arriba y en perspectiva (como el teclado numérico de Blender) |
  | `F` | encuadrar |
  | `Z` | alambre o sólido |
  | `I` | escribir en la barra |
  | Ctrl+Z | deshacer (24 pasos) |
  | Ctrl+D | duplicar |
  | Ctrl+S | guardar |
  | Ctrl+O | abrir |
  | Ctrl+N | nuevo |
  | Ctrl+C | copia la línea de texto de la pieza elegida |
  | Esc | deja de escribir, luego quita la elección y, sin nada, cierra la ventana |
- **Archivos**:
  - se guarda en `Proyectos/Modelos 3D` (`.s3d`);
  - abre `.s3d`, `.obj` y `.stl` con «Abrir», con doble clic en Archivos, con `abrir mesa.s3d` en la Terminal o arrastrándolos
    a la ventana;
  - un OBJ o un STL entra como una pieza más (una «malla») en la escena que hay.

## Desde el orbe y los agentes

«Diseña una silla en 3D», «hazme un modelo 3D de una casa», «modela una mesa de comedor» o «una taza en 3D»: la IA escribe la escena
y SOMA la comprueba. Después la guarda en `Proyectos/Modelos 3D/<título>.s3d` y la abre en Modelado 3D. «Abre el modelado 3D» solo
abre la ventana. Una pregunta («¿qué impresora 3D me compro?») no entra: hace falta un verbo de hacer o una petición sin verbo
(«una taza en 3D»).

La ruta está en `orquesta.c`, antes que las de archivos (como el jugador de Consolas, 726), así que también vale para
`pide "..."` desde un agente. `agent.c` y `shell.c` están protegidos y no se tocan.

## El formato `.s3d`

Es texto, una línea por pieza. Es lo que escribe la IA, lo que se teclea en la barra y lo que se guarda:

```
# SOMA-3D 1
titulo Mesa de comedor
cubo tablero pos=0,0,0.74 tam=1.6,0.9,0.04 color=madera
cilindro pata_1 pos=0.72,0.37,0.36 tam=0.06,0.06,0.72 color=marron
esfera lampara pos=0,0,1.9 tam=0.3,0.3,0.3 color=amarillo flota=si
cono punta pos=2,0,1 tam=1,1,2 rot=0,0,45 color=#AABBCC
malla estatua archivo=/usuario/estatua.obj pos=2,0,0.5 tam=1,1,1
```

- Metros con punto decimal, con Z hacia arriba y el suelo en z = 0.
- `pos` es el **centro** de la pieza y `tam` sus **medidas enteras** (X, Y, Z).
- `rot` son grados en X, Y y Z: primero X, luego Y, luego Z, como Blender. `rot=45` gira en planta.
- Un cilindro y un cono tienen el eje en Z; el toro está tumbado y `tam z` es su grosor; el plano no tiene grosor.
- Colores: 30 nombres (rojo, madera, cristal, ladrillo, hormigón…) o `#RRGGBB`. «Roja» y «blancas» también valen.
- Atajos que entiende la IA: `ancho=`, `fondo=`, `alto=`, `radio=`, `diametro=`, `x=`, `y=`, `z=` y «80cm», «12mm».
- Una pieza sin `pos` nace apoyada en el suelo.
- Una línea que empieza por el nombre de una pieza que ya existe la cambia, y `borra <nombre>` la quita.
- Lo que no se entiende se cuenta y se dice en qué línea, sin romper la lectura. Una frase suelta («Claro, aquí la tienes:»), las
  vallas de código, las viñetas y la línea `NOTA:` se saltan.

## La IA: comprobar y corregir una vez

Como en Partituras (463), el modelo no toca la escena: devuelve texto y SOMA lo comprueba (`m3d_problemas`). Comprueba:

- las líneas que no entiende;
- piezas con una medida cero;
- piezas que atraviesan el suelo (le dice en qué z quedaría bien);
- piezas que flotan sin nada debajo (si de verdad cuelgan o vuelan, `flota=si`).

Si algo falla, se lo devuelve **una vez** con el fallo exacto («"asiento" flota: su parte de abajo está a 0.43 m del suelo… pos z=0.02
para el suelo»). Se queda con la versión que menos falla, y lo que siga mal se dice en el aviso («Ojo: 1 cosa no cuadra»).

## Cómo está hecho

- `src/apps/m3d.c`, el modelo, sin ventana ni archivos:
  - la escena son hasta 256 piezas, en milímetros enteros;
  - cada primitiva se genera una vez en un cubo unidad, en coma fija Q16: 12 triángulos el cubo, 528 la esfera, 96 el cilindro,
    576 el toro;
  - las mallas OBJ y STL (de texto o binario) se importan hasta 65 536 triángulos;
  - además: leer y escribir el texto, exportar OBJ + MTL y STL, y las comprobaciones.
- `src/apps/m3d_vista.c`, el dibujo por programa:
  - cámara que orbita, en perspectiva;
  - recorte contra el plano cercano y contra una banda de guarda alrededor de la pantalla;
  - z-buffer con 1/z (exacto en la pantalla), sin caras traseras (los planos y las mallas se ven por las dos);
  - sombreado plano con una luz fija y otra desde la cámara;
  - además: rejilla, ejes, contorno de la elegida, alambre y un búfer de identificadores para elegir con el ratón.
- `src/apps/m3d_ia.c`, la IA: la petición, la comprobación, la corrección, su hilo y la ruta del orbe.
- `src/apps/m3d_gui.c`, la ventana. Solo vuelve a dibujar el 3D cuando cambia la escena, la cámara, la elección, el modo o el
  tamaño; si no, copia lo ya dibujado.
- **Sin coma flotante**: el núcleo se compila con `-mgeneral-regs-only`. Senos de una tabla, raíces enteras y floats del STL
  binario leídos bit a bit. La prueba de integración lo vigila.
- **OBJ con Y hacia arriba**, como lo escribe y lo lee Blender (que lo pasa a Z hacia arriba); el STL, en milímetros y con Z hacia
  arriba, como lo esperan las impresoras.

## Coste

En QEMU, con una mesa, una esfera y un toro, girando y acercando con la rueda durante 6 s:

| | |
|---|---|
| Pintar la ventana, de media | 13 ms (peor 27 ms) |
| Núcleo 0 ocupado | 13 % |
| Vueltas de 100 ms o más | ninguna |

En el ThinkPad debería ser bastante menos (QEMU emula la CPU).

## Límites conocidos y cómo crecer

- **Precisión de 1 mm** (las medidas son enteros en mm). Para piezas pequeñas de impresión basta casi siempre; si hiciera falta,
  se pasa a décimas de milímetro en `m3d_obj` y en el texto.
- **Sin jerarquía**: no hay piezas dentro de piezas. El siguiente paso natural es `padre=<nombre>` (posición y giro relativos), que
  el formato ya admite añadir sin romper archivos viejos: una clave desconocida se avisa, no se rompe.
- **Sin operaciones booleanas ni edición de vértices**: las mallas importadas se mueven, giran y escalan enteras.
- **Sin orden de Terminal**: una orden `modelado` (para guiones y para los agentes) necesita una línea en la tabla de `shell.c`, que
  está protegido. Con permiso, basta con añadirla y llamar a `m3d_gui_aplica`.
- Materiales: solo color. El MTL ya lleva un material por color, así que añadir brillo o transparencia es añadir claves.

## Pruebas

- **`tests/test_m3d_813.c`** (463 comprobaciones), que guarda capturas en PNG si se le pasa una carpeta:
  - el modelo: leer, escribir e ir y volver; cambiar y borrar; nombres libres; colores y números; el límite de 256; las mallas
    OBJ y STL (también binario); exportar y volver a importar con la misma caja; lo que no cuadra;
  - la vista: que el centro de cada pieza es esa pieza en la pantalla, que encuadrar deja todo dentro, el contorno, el sombreado,
    el alambre, la cámara dentro de una pieza y piezas de un kilómetro, sin desbordes (UBSan);
  - la IA, con un modelo de mentira: una corrección con el fallo exacto, sin modelo, basura, una corrección que no mejora, el hilo
    y qué frases son del orbe;
  - la ventana pintada: botones, panel, barra (sin IA y con IA), arrastrar piezas y la vista, rueda, teclado, renombrar, copiar,
    deshacer, guardar, exportar, abrir e importar.
- **`tests/test_modelado_813.py`**: la aplicación enganchada en el escritorio, en Archivos, en el orbe y en la compilación, y que
  no usa coma flotante.
- **QEMU**: una escena escrita con `echo` y abierta con `abrir /tmp/mesa.s3d` se dibuja en su ventana (captura en la entrega).
