# Parche 369: SOMA usa la hoja de cálculo y el procesador de textos

## Qué cambia

Cuando se le pide al orbe, al chat (modo Agente) o a un agente algo que es de un documento o de una hoja, SOMA usa las aplicaciones
en vez de contestar con texto suelto:

| Petición (ejemplos) | Qué hace |
|---|---|
| «escribe una carta a la comunidad de vecinos **en Word** por el ascensor», «redacta **un documento** sobre la historia de Cacabelos», «hazme un informe **en el procesador de textos**» | El modelo lo redacta en Markdown (título, apartados, listas, negritas). Queda en el **Procesador de textos** con sus estilos, guardado en `/usuario/Documentos/<título>.docx` (`.odt` si se dice LibreOffice/Writer/ODT) y abierto. Lo que no sabe (nombres, direcciones…) lo deja `[entre corchetes]`. Nunca pisa un archivo: «Título 2.docx»… |
| «hazme **una hoja de cálculo** con los gastos del mes», «crea **un excel** con las notas de mis alumnos», «hazme un presupuesto **en una hoja**» | El modelo da la tabla (tabuladores o tabla Markdown) con fórmulas en castellano (`=SUMA(B2:B9)`). Queda en la **Hoja de cálculo**: títulos en negrita con fondo, anchos según el contenido, primera fila fija y el nombre en la pestaña; guardada en `/usuario/Documentos/Hojas de calculo/` (XLSX, u ODS si se dice LibreOffice/Calc) y abierta. |
| «**corrige** el documento», «**traduce** mi documento al inglés», «**mejora** el documento» | Se manda el documento abierto entero al modelo y se sustituye por el resultado (con su formato). Queda sin guardar; **Ctrl+Z** en la ventana lo deshace. Si el documento cambia mientras tanto, no se toca. |
| «**resume** el documento» | El resumen sale en el chat; el documento no cambia. |

Lo que pide PDF o maquetación («documento profesional en PDF», «una presentación») sigue yendo al Maquetador (`documento`).
Lo que es explicar («¿cómo se hace una hoja de cálculo?») o programar no se toca.

Para todo lo demás (añadir un párrafo, cambiar el estilo de uno, leer una celda, poner una fórmula…), el agente con herramientas
recibe **siempre** (antes solo con la memoria activa) un resumen del documento y del libro abiertos con sus órdenes (`textos ver`,
`textos cambia N …`, `hoja pon B5 =…`) cuando la misión habla de ellos. Y esas misiones ya no van a la «respuesta directa» sin
herramientas.

## Archivos

- `src/apps/oficina.c/.h`: redactar el documento, preparar la hoja, editar el documento abierto, el contexto para el agente y las
  piezas puras (título, nombre de archivo seguro, extensión, filas de una tabla).
- `src/agent/agent_ruta.c/.h`: `ar_oficina()` (y `ar_direct_ok` deja estas misiones al bucle con herramientas).
- `src/agent/agent.c`: la ruta (después del correo y las noticias, antes de investigar) y el contexto siempre.
- `src/agent/memoria.c`: el contexto de la hoja ya no lo pone la memoria (lo pone `oficina_contexto`, con o sin memoria).

## Pruebas

`tests/test_oficina_369.c` (52 comprobaciones): las rutas con frases reales y las que no deben coger; las piezas puras; de punta a
punta con el modelo simulado: la carta (DOCX guardado con estilos, ventana abierta, sin pisar archivos), corregir y deshacer,
resumir sin tocar, el modelo sin contestar, el contexto del agente, y la hoja (XLSX guardado, la fórmula calcula 66,40, títulos en
negrita, tabla en Markdown, respuesta sin tabla). También pasan las pruebas anteriores de rutas, correo, investigar y Paint.
