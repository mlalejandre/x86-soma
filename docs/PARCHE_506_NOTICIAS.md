# Parche 506 · Noticias: fotos siempre encuadradas

Petición del propietario: «Las fotografías de las noticias no se encuadran en ocasiones de forma correcta y ocupan toda la
pantalla de la interfaz o incluso se sobreponen al texto. Revísalo y mejora la aplicación para que la experiencia sea premium.»

## Qué pasaba

Las miniaturas se pedían «hasta 96×72», pero esa reducción solo la hacía el decodificador de JPEG, y a saltos de ×2. Una foto PNG
o WebP (o un JPEG que no se podía reducir lo bastante) llegaba entera, por ejemplo de 1600×900, y se pintaba tal cual a la
derecha del titular: tapaba la lista, el texto de las otras noticias y hasta el resumen.

## Qué cambia

- **Cada foto se encuadra en su hueco**, como `object-fit: cover`: se recorta por el centro, un poco por encima de la mitad
  porque las caras suelen ir arriba, y se reduce promediando píxeles, sin dientes de sierra. Se hace una vez, en el hilo que
  descarga las imágenes. Lo que se guarda es siempre del tamaño justo, así que no puede salirse de su sitio.
- **Miniaturas de 112×84** con las esquinas redondeadas. Mientras llegan, un hueco gris con el dibujo de una foto, para que
  el texto no salte. Un píxel de seguimiento o un icono (menos de 24 px) no cuenta como foto.
- **La primera noticia, en grande** (Portada y cada categoría, no en «Buscar con IA»): foto a lo ancho de la lista en 16:7, con
  el titular más grande, el medio y la hora y dos líneas de entradilla. La foto no pasa de 260 px ni de un tercio del alto de la
  lista. En una ventana pequeña no sale y la lista es la de siempre. Si esa noticia no trae foto, o no se puede leer, también va
  como las demás.
- **Más aire**: cada noticia ocupa 100 px. El medio y la hora van justo debajo del titular, tenga una línea o dos. Con una sola
  línea, la entradilla puede ocupar dos.
- Con el tema claro las fotos se ven tal cual y el resto pasa a claro.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, un canal RSS propio servido desde el anfitrión con fotos PNG 1600×900, JPEG 1200×1600 (vertical), PNG 900×300 y JPEG 2000×1000 | todas en su hueco de 112×84, recortadas sin deformar; la primera en grande a lo ancho; nada se sale ni tapa texto |
| la misma ventana sin maximizar (pequeña) | sin la foto grande: la lista de siempre |
| tema claro | fotos intactas; tarjetas, texto y esquinas en claro |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas (con las de noticias) | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint): 14 bien, ninguna falla |

Archivos: `src/apps/noticias_gui.c`. Marcas: `SOMA_506_NOTICIAS`.
