# SOMA_1099_REALES - el navegador autonomo, en webs de verdad

Probado en QEMU con webs reales y un modelo contestado a mano. Encargos completos: trenes Madrid-Sevilla con precios en **renfe.com**, el tiempo de
Granada en **aemet.es**, hoteles en Sevilla en **booking.com**, un libro en **casadellibro.com**, una consola con filtro y orden por precio en
**idealo.es**, la nota de una pelicula en **filmaffinity.com** y una busqueda en **youtube.com** y en **instant-gaming.com**. En Google Vuelos se llego
hasta elegir las fechas.

## Lo que ve el modelo

- **Los nombres, como los lee un lector de pantalla**: los dias de un calendario salen "16/1/2027, 64 dolares", no "16 ????". Lo que va en una
  `<slot>` da nombre a su enlace.
- **Menos ruido**: ni dias pasados, ni puntos de carrusel, ni cajas que solo envuelven un campo, ni opciones repetidas, ni letras de iconos
  ("arrow_back"). Los apagados seguidos, en un renglon.
- **Los dibujos pequenos con su `alt`** ("Cielo despejado"): el tiempo de AEMET solo estaba en los dibujos.
- **Lo que tapa la pagina, primero**, y despues lo de debajo, avisando de que esta tapado.
- **El texto de media web se perdia**: si la lista de letras acababa en "Segoe UI Symbol" (la de Bootstrap), los textos cortos pasaban por iconos.
- **Una ficha se llama como lo que es** ("Grand Theft Auto VI -19%"), no "-19%" ni "Guardar en favoritos". Lo que sale repetido, una vez.
- **Un campo tapado por su propia lupa** y una casilla escondida bajo su rotulo salen en la lista. Las letras invisibles, no.
- Cada rotulo en su fila y "40,40" con su "EUR" en el mismo renglon.
- El titulo y la direccion son los de la pagina que se ve. Salian los de la anterior.

## Lo que hace

- **Espera a que la pagina acabe**: a una recien abierta, hasta que deja de crecer; tras pulsar, un momento; si dice "Estamos buscando", mas.
- Un campo que la pagina rehace al pulsarlo (renfe.com) se escribe igual.
- **Comprueba lo que ha escrito**: si la pagina se ha comido letras, lo escribe otra vez, y si no se ve en ningun campo se lo dice al modelo.
- Rechazar o limitar las cookies no pide permiso.
- Si escribes `wallapop.com`, `es.wallapop.com` vale. En los sitios que alojan a cualquiera (blogspot.com...), no.
- **La peticion al modelo es siempre UTF-8 valido.** Con una letra rota, el servidor la rechazaba y el encargo se acababa.
- Una pagina en blanco o que pide comprobar que hay una persona se dice, y no se intenta pasar.

## Pruebas

`tests/web/reales_1099.html`, `tests/web/fichas_1099.html`, `python3 tests/test_motor_web_959.py 1099` y `tests/test_nav_agente_1024.c`.

## Limites

El Pais, PcComponentes, MediaMarkt y Skyscanner piden comprobar que hay una persona desde la red donde se ha probado, y Amazon contesta en blanco. SOMA lo dice y no lo
rodea. Lo mismo milanuncios.com e infojobs.net tras unas cuantas busquedas. En tu conexion puede ser distinto.

En el emulador, unas 200 veces mas lento que un equipo de verdad, gog.com se cansa de esperar y store.steampowered.com y autoscout24.es se quedan a medias. Las
mismas paginas, guardadas y abiertas a velocidad normal en el banco de pruebas, funcionan.
No se ha probado con el modelo propio de SOMA ni en el portatil.
