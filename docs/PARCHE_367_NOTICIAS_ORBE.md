# Parche 367: las noticias del orbe salen de la aplicación Noticias

## Qué cambia

Cuando se le pregunta al orbe (o al chat en modo **Agente**) por las noticias, la respuesta la da la **aplicación Noticias** y no una
búsqueda general en Internet:

1. `nt_intencion` (src/apps/noticias_rss.c) mira si la petición pide noticias y de qué: categoría (Portada, España, Local, Mundo,
   Economía, Tecnología, Ciencia, Salud, Deportes, Cultura, por sus nombres y por palabras como «locales», «nacionales»,
   «internacionales», «tecnológicas», «fútbol», «bolsa»…) o un lugar escrito con mayúscula («de Villafranca del Bierzo», «en León»).
2. `noticias_responde` (src/apps/noticias.c) carga los titulares de la app (o usa los de hace menos de 10 min) y su **resumen con IA**
   (el mismo de la ventana: cita cada titular [n] y termina con las fuentes). Si ya había un resumen reciente de esos titulares, lo
   reutiliza. Si el modelo no contesta, da los titulares.
3. Un lugar distinto del configurado en Local se consulta **una vez** (Google Noticias por búsqueda de ese lugar), sin cambiar Local.
   Si se piden «noticias locales» y no hay lugar configurado, se pide el lugar.

Siguen por la búsqueda en Internet (parche 288) las peticiones que no son «dame las noticias»: investigar, un tema concreto
(«noticias sobre la vivienda», «acerca de…», «relacionadas con…»), escribir un informe o guardar.

En el chat, la fase del agente dice «Leyendo la aplicación Noticias».

## Imágenes de los titulares

`nt_rss` guarda en `nt_item.img` la imagen de cada titular si el canal la trae: `media:content` (de imagen), `media:thumbnail`,
`enclosure` de tipo imagen o la primera `<img>` de la entradilla. En la ventana, los titulares con imagen llevan su miniatura
(96×72) a la derecha. Se piden **después del texto**: solo cuando los titulares están cargados y no se está haciendo el resumen; un hilo
las baja por netsvc y las decodifica en imgdec (ring 3), de una en una (hasta 24 en memoria).

Google Noticias no incluye imágenes en sus canales RSS (y sus enlaces son redirecciones que necesitan JavaScript), así que las
miniaturas salen con los canales propios que las traigan (la mayoría de los periódicos).

## Pruebas

- `tests/test_noticias_orbe_367.c` (27): categorías por nombre y por palabras, lugares compuestos y con tilde, «España» como categoría y
  no como lugar, lo que no debe interceptarse (investigar, temas, informes, guardar, otras peticiones) y las imágenes de seis canales.
- `tests/test_noticias_337.c` (39) sigue igual.
- La respuesta completa (descarga + resumen con el modelo) y las miniaturas se han compilado; falta verlas en el equipo con red.
