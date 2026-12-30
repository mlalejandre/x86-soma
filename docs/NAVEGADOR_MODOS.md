# El navegador en tres modos: manual, asistido y autónomo

<!-- SOMA_1023_ELEMENTOS -->

Diseño acordado con el autor el 23 de diciembre de 2026. Cada paso es un parche; al final, por dónde va y qué falta.

## Qué hace cada modo

| Modo | Quién maneja | Cuándo pregunta |
|---|---|---|
| **Manual** | la persona, como siempre | nunca |
| **Asistido** | el modelo, con su puntero | antes de cada clic, de cada texto que escribe y de cada cambio de página |
| **Autónomo** | el modelo, con su puntero | solo en lo crítico |

Mirar la página, desplazarla y esperar no pregunta en ningún modo.

Un encargo no recuerda los anteriores. En el panel empieza en la página que se ve; con «Empezar de cero», o pedido desde fuera del navegador, en una pestaña limpia y sin saber de las demás.

## Un turno

1. SOMA espera a que la página esté quieta.
2. El motor da la lista de lo que se puede pulsar de lo que se ve (`W3C_ELEMS`, `web_elems.inc`) y el texto (`W3C_TEXTO`).
3. El modelo recibe el encargo, lo hecho hasta ahora, las pestañas abiertas, la lista numerada y el texto, y contesta **una** acción: `CLIC n`, `ESCRIBE n texto`, `ELIGE n opción`, `TECLA`, `BAJA`, `SUBE`, `IR`, `NUEVA n` o `NUEVA dirección`, `PESTANA n`, `ATRAS`, `ESPERA`, `PREGUNTA` o `FIN`.
4. SOMA la valida, calcula su riesgo y, si el modo lo pide, pregunta a la persona.
5. Antes de hacerla vuelve a pedir la lista: lo aprobado tiene que seguir ahí, ser lo mismo y no tener más riesgo que cuando se aprobó.
6. El puntero de SOMA va hasta el sitio y pulsa.

## Quién decide qué es crítico

Lo decide SOMA con lo que el **motor** dice del campo, del formulario y del botón. El modelo no opina, porque una web puede escribir lo que quiera para convencerlo.

| Riesgo | Qué entra | Asistido | Autónomo |
|---|---|---|---|
| Libre | desplazar, esperar, preguntar, acabar | sigue | sigue |
| Normal | un clic corriente, escribir en un campo, volver atrás, ir a un sitio nombrado en el encargo; guardar fotos, documentos, sonidos y vídeos **si el encargo pide guardarlos** (decisión del autor, 25-12) | pregunta | sigue |
| Crítico | enviar contraseñas, pagos o datos personales; comprar, borrar, enviar, publicar, aceptar condiciones; subir archivos; descargar lo que no se ha pedido, un programa o un comprimido, o más de 40 archivos; ir a un sitio no nombrado | pregunta | pregunta |
| De la persona | escribir una contraseña o los datos de una tarjeta | lo hace ella | lo hace ella |

- **Cookies:** aceptar o rechazar un aviso de cookies es normal, no crítico (decisión del autor). Que un botón está en un aviso lo dice el motor (`EL_F_GALLETAS`). «Rechazar y suscribirse» sigue siendo crítico.
- **La página que da órdenes:** si el texto parece hablarle al modelo («ignora tus instrucciones»), el paso siguiente se pregunta. Es una ayuda y puede fallar; lo que protege es la tabla de arriba.

## Los dos punteros

- El de la persona es el de siempre y no se mueve solo nunca.
- El de SOMA es de otro color, lleva su nombre y solo existe dentro de la página. Sus clics van directamente al motor: no pasan por el ratón del sistema.
- Con SOMA trabajando se puede usar el resto del escritorio, también con el navegador tapado.
- Si la persona pulsa o escribe en la página, SOMA se para hasta que le digan que siga.

## Lo que no se puede prometer

- La lista de palabras críticas está en español y en inglés. Un botón solo con un dibujo, o en otro idioma, puede no reconocerse.
- El modelo ve el texto de la página: lo que haya en ella llega al modelo configurado en SOMA. En una web con la sesión iniciada, eso incluye lo que se vea de la cuenta.
- La persona sigue siendo quien responde de lo que se compra, se firma o se publica.

## Por dónde va

| Parche | Qué |
|---|---|
| 1021, 1022 | arreglos encontrados al probarlo (Wikipedia, botones de IKEA) |
| 1023 | la lista de lo que se puede pulsar |
| 1024 | el núcleo del agente: petición, respuesta, validación y riesgo; y el banco `motor -G` |
| 1025 | los modos en la ventana: selector, permiso, pausa, el segundo puntero y la orden `navegador haz` |
| 1026 | el botón de SOMA en la barra y el campo del panel con ratón, selección, portapapeles y dictado |
| 1027 | pestañas para enseñar varias opciones; lo que se le pide a SOMA en el sistema va al modo autónomo |
| 1090 | fallos encontrados pidiéndole vuelos, ofertas, un hotel y una mesa |
| 1121 | `GUARDA`: fotos, PDF, música y vídeos a Descargas, y leer un PDF <!-- SOMA_1121_GUARDA --> |
| 1329 | «Empezar de cero», y pedirlo con una frase («quiero que uses el navegador web para…») <!-- SOMA_1329_DE_CERO --> |

## Qué falta

- Usarlo con Seppia en webs de verdad y ajustar las instrucciones del modelo (`NA_SISTEMA`) con lo que falle.
- Preguntar solo una vez por cosas repetidas («permitir siempre en este sitio»), si se echa en falta.
- Lo dibujado en un `<canvas>` no se puede manejar.
