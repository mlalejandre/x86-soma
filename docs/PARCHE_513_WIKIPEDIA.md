# Parche 513 · Wikipedia rehecha

Petición del propietario: «La aplicación de Wikipedia hay que rediseñarla por completo. La primera carga de la Wikipedia sin
conexión bloquea el equipo hasta que se carga por completo; una vez cargada no puedo hacer scroll arriba o abajo de ningún modo.
Las búsquedas directas no funcionan. No puedo ver ningún artículo. Quiero que interactúes tú con ella para que detectes tú mismo
los bugs y los soluciones.»

## Cómo la he probado

He hecho una Wikipedia de prueba con **libzim 9**, la misma biblioteca con la que Kiwix hace las suyas. Tiene 20 000 artículos con el
HTML de mwoffliner (secciones `<details>`, ficha, notas, enlaces relativos `./Artículo`), 6 700 imágenes WebP, redirecciones
(«Einstein» → «Albert Einstein»), portada en `mainPage` y compresión zstd: 42 MiB, ZIM 6.3 sin la lista por título en la
cabecera, como las de 2024 y 2025. La copié al pendrive de pruebas (con el «._» de macOS al lado), arranqué SOMA en QEMU con ese
pendrive y usé la ventana con el ratón y el teclado. Además, un programa en el anfitrión repite con esa ZIM los mismos pasos que
`wiki.c` (abrir, buscar, resolver, descomprimir y pasar a Markdown).

## Qué fallaba

- **Se congelaba al abrir.** La ventana buscaba el .zim en los discos y lo abría en el hilo del escritorio, y para las ZIM nuevas
  además **cargaba entera la lista por título**: con la Wikipedia completa son decenas de MiB leídos del pendrive. Si no cabía en
  memoria de un trozo, la lista se quedaba vacía, y entonces no había búsqueda.
- **Buscar congelaba y no encontraba.** Cada tecla buscaba en el disco desde el hilo del escritorio, esperando además a que el
  hilo que carga el artículo y sus imágenes soltase el archivo. Con la Wikipedia con imágenes eso es casi siempre: la ventana
  dejaba de responder, también al desplazamiento. Y la lista por título de las ZIM nuevas no trae las redirecciones: «Einstein»
  no aparecía.
- **Los enlaces no se podían pulsar**: el HTML pasaba a texto plano. Una vez en la portada no había forma de llegar a un
  artículo si la búsqueda fallaba.
- Al leer un enlace, el hilo del artículo podía perder una petición hecha justo cuando terminaba la anterior.

## Cómo queda

- **Nada espera en la ventana.** Abrir la ZIM, buscar mientras se escribe y cargar artículos e imágenes van en segundo plano.
  Mientras, se ve «Abriendo la Wikipedia…» con su animación, o la barra de carga arriba, y el artículo anterior sigue a la vista.
- **La lista por título no se carga**: se lee del archivo el índice que hace falta, cuando hace falta (sin comprimir, que es lo
  normal). Si va comprimida se carga en segundo plano, como mucho 32 MiB. Además se busca **por la ruta**, que tienen todas las ZIM:
  salen las redirecciones («Einstein», «Lynx pardinus») y se encuentra algo aunque la lista por título falte.
- **Barra nueva:** Atrás y Adelante (el historial de lo leído, que vuelve a la altura donde se estaba), el buscador con
  sugerencias que llegan solas (y «Buscar «…»» o «Ningún título empieza así»), Inicio, **Al azar**, Preguntar (la IA con la
  Wikipedia) y Biblioteca. El primer clic en el buscador selecciona lo escrito, para escribir otra cosa.
- **El artículo:** los **enlaces se pulsan** y se resaltan al pasar. Con la ventana ancha hay un **índice de secciones** a la
  izquierda que marca dónde estás y lleva a cada una. **Desplazamiento** con la rueda, la barra de la derecha (se arrastra o se
  pulsa donde quieras), las flechas y Re Pág / Av Pág. Retroceso vuelve atrás.
- Colores del escritorio: oscuro, y claro con el tema claro. Las imágenes se ven tal cual. La ventana abre grande.
- La IA sigue leyendo el texto sin los enlaces.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU + pendrive con la ZIM de 42 MiB: `wiki` | la portada aparece sola (ya estaba en la primera captura, 35 s después de pedirla), con el índice a la izquierda |
| escribir «einst» | sugerencia «Einstein» (una redirección); Intro abre «Albert Einstein» con su imagen WebP |
| clic en el enlace «Madrid» del artículo | abre «Madrid» |
| rueda hacia abajo | el artículo baja (antes, con la ventana congelada, no) |
| Atrás | vuelve a la portada; Adelante se enciende |
| Al azar | un artículo cualquiera |
| tema claro | barra, papel y texto en claro; enlaces azules |
| anfitrión, la ZIM de 42 MiB: buscar «lince», «madrid», «avila», «einstein», «lynx» | todas encontradas (antes, «einstein» y «lynx», no) |
| `test_wiki_438` (+3: enlaces internos, de la página y externos, corchetes) y `test_wiki_494` (+3: búsqueda por ruta, sin lista por título) | 26 y 18 comprobaciones, 0 fallos |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint, correo, partitura): 20 bien, ninguna falla |

No he podido probar con la Wikipedia en español completa (100 GiB) ni con tu ThinkPad. Si algo sigue sin ir con tu archivo, dime
su nombre exacto (por ejemplo, `wikipedia_es_all_nopic_2025-10.zim`) y qué ves.

Archivos: `src/apps/wiki_gui.c` (rehecha), `src/apps/wiki.c`, `src/apps/wiki.h`, `src/apps/zim.c`, `src/apps/zim.h`,
`src/apps/wiki_md.c`, `src/ui/gui_fotograma.c`, `tests/test_wiki_438.c`, `tests/test_wiki_494.c`. Marcas: `SOMA_513_WIKI`.
