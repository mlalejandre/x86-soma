# Parche 737 — La lista de tus ROM: Consolas ya no busca al abrirse

Marcadores: `SOMA_737_LISTA_ROMS` y `SOMA_737_CARATULAS_GUARDAR`

## El fallo

Cada vez que se abría Consolas, se recorrían las carpetas y los pendrives buscando ROM:

- se leía la cabecera de cada archivo;
- por cada ROM se preguntaba cuatro o cinco veces al disco si tenía una imagen al lado.

Desde el parche 732 eso iba en un hilo aparte. Aun así, con muchas ROM en un USB el disco quedaba ocupado y el sistema se
ralentizaba, o se paraba, durante un par de minutos. También se volvía a buscar entero:

- al meter un pendrive;
- al jugar a una ROM abierta por su ruta;
- al quitar una carátula elegida a mano;
- tras ordenar las descargas.

## El arreglo

**La lista** (`/etc/juegoteca_roms.txt`). Está vacía la primera vez. Guarda:

- cada ROM: tamaño, consola y ruta;
- el índice de carátulas: las de las carpetas de carátulas, las descargadas, las elegidas a mano y las de al lado de cada ROM.

**Al abrir Consolas** solo se lee esa lista: no se toca ninguna ROM, ni el USB, ni las carpetas. Se ve al momento.

**Buscar solo cuando se pide:**

- con el botón «Buscar» de la Juegoteca, o «Buscar ROM nuevas» en la bienvenida;
- o con `megadrive roms busca` en la Terminal.

La búsqueda va en su hilo, como antes, y al acabar guarda la lista. Ni meter un pendrive ni abrir la ventana busca solo.

**Lo demás se apunta sin buscar:**

- la ROM que abres (por su ruta, desde Archivos o desde el jugador);
- las que bajas;
- las que «Ordenar» lleva a su carpeta (se cambia su ruta en la lista);
- las carátulas que se bajan o eliges.

**Las imágenes al lado de cada ROM** (`juego.png` junto a `juego.md`) se miran solo al buscar o al apuntar una ROM nueva, y
quedan en la lista. Al pintar ya no se pregunta al disco.

La primera vez, con la lista vacía, la bienvenida lo dice y ofrece «Buscar ROM nuevas».

## Carátulas que «se bajaban pero no se guardaban»

Con el 735, la carátula ya llega, pero en tu equipo no se podía guardar en `/modelos/roms/caratulas`. Ahora:

- el aviso dice el motivo exacto que da la unidad (por ejemplo, «no queda sitio» o «solo lectura»);
- si la carpeta de ROM no deja, la carátula se guarda en `/usuario/caratulas/<consola>` y se usa igual. El aviso dice dónde quedó
  y por qué.

## Pruebas

- **`test_mdapp_372` (+7):**
  - la ROM abierta se apunta;
  - la lista se lee tal cual, sin mirar los archivos ni el USB y sin buscar nada;
  - las líneas malas se saltan y una ROM no se repite;
  - sin lista, la biblioteca empieza vacía (captura `737_lista_vacia.png`);
  - `megadrive roms busca` busca y guarda;
  - la ROM vuelve a la lista al jugarla.
- **`test_caratula_698` (+1):** si la carpeta de ROM no deja escribir, la carátula va a `/usuario/caratulas` y entra en el índice.
- **QEMU** (`prueba_consolas_577`, Mega Drive y Game Boy): 32 de 32. El jugador sigue encontrando tus juegos, porque la ROM abierta
  queda en la lista.
