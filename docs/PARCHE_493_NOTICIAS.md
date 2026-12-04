# Parche 493 · Noticias: DuckDuckGo primero, el maquetador investiga y las fuentes enlazadas

Petición del propietario: «mejorar la búsqueda de noticias priorizando DuckDuckGo y relegando a Google, ya que da numerosos fallos.
Sobre todo el agente: cuando le pido "busca las noticias actuales sobre criptomonedas y hazme un resumen utilizando el maquetador",
no encuentra las noticias y después no hace el trabajo. Intenta enlazar las noticias.»

## Qué fallaba

- **La frase no llegaba a ningún sitio útil.** «las noticias *actuales* sobre…» no la reconocía la búsqueda de noticias (solo
  «noticias sobre», «noticias de»…) y el maquetador tampoco la tomaba (pedía «informe/documento», no «resumen»). Acababa en el agente
  general, que sin herramientas de noticias se quedaba a medias.
- **El maquetador no buscaba nada:** escribía de memoria (con noticias viejas o inventadas).
- **Todo dependía de Google Noticias**: si Google respondía con error o con su página de cookies, no había noticias.

## Qué cambia

- **DuckDuckGo primero.** «Buscar con IA» (aplicación Noticias, la orden `noticias busca` y SOMA) busca cada consulta en DuckDuckGo
  (versión ligera, con el periodo pedido: día, semana, mes o año); solo si trae menos de 4 resultados se completa con Google Noticias.
  Lo que responde DuckDuckGo se lee en el servicio aislado `leesvc`, como antes; el núcleo solo convierte el texto ya limpio en
  titulares (con el medio sacado de la dirección y las entidades `&eacute;`, `&#243;`… resueltas).
- **Categorías sin Google por delante.** Portada, España, Mundo, Economía, Tecnología, Ciencia, Deportes y Cultura leen primero
  canales de medios (El País, 20minutos, Europa Press, BBC Mundo, Xataka, Marca); Google Noticias solo completa si hay menos de 15
  titulares. Si algún canal falla pero hay titulares, no se muestra como error. Local sigue buscando el lugar.
- **El maquetador investiga antes de redactar.** Si la petición habla de noticias o de actualidad, primero busca las noticias (lo
  anterior) y, si pide buscar en Internet, investiga (`investiga`). Lo encontrado, con sus enlaces, es la base del documento: el modelo
  debe citarlo y enlazar cada fuente (`<a href>`), con una sección «Fuentes». **Si no encuentra nada, no hace el documento** y lo dice
  (antes se lo inventaba). Nombrar el maquetador basta para que lo use («…utilizando el maquetador»), y un «resumen» maquetado cuenta.
- **Frases nuevas** para la búsqueda de noticias: «noticias actuales sobre/de», «noticias más recientes sobre/de», «noticias de hoy
  sobre», «noticias importantes sobre/de», «noticias de actualidad sobre», «noticias nuevas sobre».
- **Las noticias, enlazadas.** El informe de «Buscar con IA» termina con las fuentes como enlaces y la respuesta de SOMA lista los
  titulares con su enlace. **En el panel de SOMA, un clic en un enlace lo abre en el Navegador** (antes los enlaces solo se subrayaban).
- La respuesta del maquetador sale en líneas (antes, todo seguido en el panel) y dice cuántas fuentes encontradas usó.

Para las pruebas en QEMU (sin Internet de verdad): con `/etc/noticias_pruebas.conf` (`base=http://10.0.2.2:8000`) cada descarga de
Noticias va a un servidor local con respuestas fijas. Sin ese archivo no cambia nada.

## Pruebas

| Prueba | Resultado |
|---|---|
| `tests/test_noticias_493.c`: dirección de DuckDuckGo (idioma, periodo, codificación), resultados → titulares enlazados (sin el salto de DuckDuckGo, sin `javascript:`, entidades resueltas, título con dos puntos), canales de medios por categoría, frases nuevas (19 comprobaciones) | PASS |
| `tests/test_docgen_248.c` (+4: el maquetador nombrado, «resumen», actualidad, buscar en Internet) | PASS |
| QEMU con modelo y buscador de prueba: «busca las noticias actuales sobre criptomonedas y hazme un resumen utilizando el maquetador» → 3 búsquedas en DuckDuckGo (ninguna a Google: bastaron), el modelo recibe las 4 noticias con enlaces y el Procesador de textos abre «Resumen de noticias sobre criptomonedas» con las fuentes enlazadas | PASS |
| QEMU: «busca las noticias actuales sobre criptomonedas» → informe y titulares enlazados en el panel (tildes bien) y la aplicación Noticias en «Buscar con IA»; un clic en un titular del panel abre el Navegador en esa dirección | PASS |
| QEMU: Noticias → Portada lee El País, 20minutos y Europa Press y luego Google (pocos titulares en la prueba) | PASS |
| `make hz-check` (los 15 escenarios) | PASS |
| Todas las pruebas del anfitrión (162) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

No se ha probado contra DuckDuckGo, Google ni los medios reales (este entorno no tiene Internet): las direcciones de los canales son
las públicas de cada medio y el formato de DuckDuckGo es el que ya leía SOMA (`investiga`).

## Cómo se quita

`python3 parche_493_noticias.py --revertir` y `make`.
