# Una sesión con SOMA como usuario corriente (parches 483–488)

Informe de una sesión de uso real en QEMU (x86_64, 2560×1440 y 1920×1080, arrancando desde el pendrive de 4 particiones, con un
modelo de lenguaje de pruebas que responde en unos 2 s), haciendo lo que haría cualquiera: escribir una partitura con IA, redactar
una carta, mirar la carpeta de trabajo y navegar. Lo encontrado se ha comparado con lo que hacen Windows 11, macOS y GNOME, y se
ha arreglado en los parches 483 a 488.

## Lo que ya estaba bien

- **Partituras con IA**: pedir «un vals» da una partitura de verdad, con nota explicativa, que se puede tocar, cambiar y guardar.
- **Procesador de textos** con panel de IA (Sustituir, Insertar, Copiar): a la altura de lo que ofrecen Word o Pages con su asistente.
- **Abrir archivos** desde Archivos con doble clic, en su aplicación.
- **Las páginas web locales** se ven bien, Ctrl+L funciona.
- La barra de Horizonte: siempre en el mismo orden, con fichas por ventana, Alt+Tab y la ayuda con F1.

## Lo que encontraría (y reclamaría) un usuario real

| Gravedad | Problema | Cómo lo hacen Windows / macOS / GNOME | Parche |
|---|---|---|---|
| **Pérdida de datos** | Cada documento nuevo se llamaba `Documento.docx`; el segundo pisaba al primero sin avisar | Word y Pages proponen la primera línea como nombre y nunca sobrescriben sin preguntar | **483** |
| **Pérdida de datos** | Sin la unidad USUARIO (arranque desde el ISO) se guardaba en `/tmp` sin decirlo | Un sistema «live» avisa de que no hay almacenamiento persistente | **483** |
| **Grave** | **Esc en el navegador, o con el escritorio vacío, cerraba el escritorio entero** y dejaba la consola de texto | Ningún escritorio sale a la consola con una tecla corriente | **486** |
| Alta | La respuesta a una pregunta hecha desde Inicio con ventanas abiertas se escribía en el fondo, tapada; «respuesta lista» abría un chat vacío | Copilot (Windows) y Siri/Spotlight (macOS) responden en un panel propio | **484** |
| Alta | El orbe animado del fondo gastaba CPU sin aportar nada con ventanas abiertas (y repetía lo que ya hace la barra) | Los escritorios están quietos en reposo | **484** (19,2 % → 12,2 % de CPU de QEMU en reposo) |
| Media | Archivos: todas las carpetas «0 elementos»; «Almacén: RamFS»; las partituras como «Archivo» con su formato interno a la vista; los .docx «(contenido binario)» | El Explorador, el Finder y Nautilus cuentan elementos, dicen en qué disco está y qué es cada archivo | **483** |
| Media | Partituras proponía `Vals_de_la_manana.spt` y la segunda con el mismo título pisaba a la primera | Nombres con espacios y tildes; «nombre 2» si existe | **483** |
| Media | «quiero escribir una partitura» o «escribir una carta al ayuntamiento» no proponían ninguna aplicación | La búsqueda de Windows y Spotlight entienden frases sencillas | **485** |
| Media | Página de inicio del navegador: la demostración del motor («Ring 0», «bare-metal») | Una página con buscador y accesos | **486** |
| Media | Alt+Izquierda no volvía atrás | Atajo universal | **486** |
| Media | En primeros pasos, el botón «Saltar» de la IA **se saltaba la IA** aunque hubieras escrito la dirección | El botón principal siempre es el paso siguiente | **487** |
| Baja | Jerga en primeros pasos: «LAN», «llama.cpp», «embeddings», «UTC (Linux, Mac)», «/voces», «primeros_pasos»; «Espana» | Textos para cualquiera | **487** |
| Baja | El consejo de los botones de la ventana decía «– ? ×» y «? la maximiza» (la fuente no tiene el cuadrado) | — | **487** |
| Baja | La barra decía «SOMA libre» mientras la IA de Partituras o del Procesador trabajaba | La barra de tareas muestra la actividad | **488** |
| Baja | «Abrir Mis archivos (para buscarlo tú)» repetido junto a «Mis archivos»; Inicio translúcido (se veía el orbe detrás) | — | **485** |

## Comparación con los sistemas de siempre (después de 483–488)

| Aspecto | Windows 11 | macOS | GNOME | SOMA con Horizonte |
|---|---|---|---|---|
| Lanzar algo con el teclado | Tecla Windows y escribir | Cmd+Espacio (Spotlight) | Tecla Super y escribir | Tecla Windows **o empezar a escribir** con el escritorio vacío; entiende frases |
| Asistente | Copilot en un panel lateral | Siri / Apple Intelligence | — | **SOMA en el panel lateral**: responde ahí, con formato; copiar, guardar, parar; avisa en la barra si cierras antes |
| Ventanas mientras el asistente está abierto | El panel las tapa | — | — | **Se apartan y vuelven a su sitio exacto** (en pantallas estrechas, el panel va encima) |
| Saber qué hace el sistema | Iconos de la bandeja | Barra de menús | Barra superior | Estado de SOMA en la barra, también para la IA de las aplicaciones; el borde de una ventana brilla mientras su programa trabaja |
| Guardar un documento nuevo | Word: la primera línea como nombre | Pages: igual | Según la aplicación | Primera línea, sin pisar nunca otro archivo |
| Deshacer un gesto de ventana | No | No | No | «Deshacer» unos segundos tras apartar o maximizar |
| Coste en reposo | Bajo | Bajo | Bajo | Bajo: fondo quieto y latido a 4 por segundo con el escritorio vacío |

Lo que SOMA tiene y los demás no: un asistente que **trabaja dentro del sistema** (abre aplicaciones, compone partituras, maqueta
documentos) en vez de un chat aparte, columnas y pilas de ventanas sin configurar nada, y la IA local o en tu red sin cuentas.

## Lo que queda (recomendaciones, sin hacer)

1. **Consejos al iniciar**: la tarjeta sale en cada arranque y tapa la parte de abajo de las aplicaciones (por ejemplo, el campo
   «Pedir» del Procesador de textos). Mejor: que el recorrido se muestre una vez, que recuerde los consejos ya cumplidos entre
   arranques, y en una esquina (como las notificaciones de macOS y Windows). Con Horizonte, la ayuda F1 no tiene la casilla
   «Consejos al iniciar»: habría que añadirla.
2. **Páginas de error del navegador** sin tildes y con jerga de desarrollo («...inicia antes tools/web_gateway.py»): están en
   `src/apps/web_page.c`, archivo protegido. Propuesta de texto: «No se ha podido abrir la página. Comprueba la dirección y que hay
   conexión a Internet.»
3. **Diálogo de guardar** de Partituras y del Procesador: hoy es una ruta escrita a mano. Mejor un diálogo con las carpetas de
   Mi unidad como botones y el nombre propuesto seleccionado.
4. **Exportar o imprimir una partitura en PDF**, y que la partitura compuesta desde SOMA vaya a Documentos (hoy, a Audio).
5. **Escala de la interfaz** en pantallas de 2560×1440 o más: todo se ve pequeño. Un ajuste «Tamaño del texto y la interfaz».
6. **Copiar texto de una página web** (hoy solo la dirección de un enlace o de una imagen).
7. Los nombres de las zonas horarias (`src/core/zona.c`, protegido) sin tildes en el resto del sistema (el asistente ya las pone).

## NO EJECUTADO

- Nada de esto se ha probado en el ThinkPad T480s ni con un modelo de lenguaje real: todo en QEMU con un modelo de pruebas.
- No hay pruebas con personas: el guion de `docs/HORIZONTE_FINAL.md` sigue valiendo, ahora con el panel lateral.
- El dictado (mantener Alt) dentro del panel no se ha podido probar (QEMU sin micrófono).
