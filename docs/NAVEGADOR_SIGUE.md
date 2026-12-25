# El navegador: dónde está y cómo seguir

<!-- SOMA_1020_RELEVO -->

Estado a 25 de diciembre de 2026, tras los parches 959 a 1112. <!-- SOMA_1112_SUBRAYADO --> Para continuar, pega el mensaje de
[`EMPEZAR_SESION.md`](EMPEZAR_SESION.md) con esta última línea:

```
Lo que quiero ahora: sigue con el navegador por el apartado «En qué punto estamos» de docs/NAVEGADOR_SIGUE.md.
```

## En qué punto estamos (25 de diciembre de 2026)

**Lo que pidió el autor, en este orden:** que las webs carguen más rápido, porque aún nota mucha diferencia con Chrome y Safari; después,
encargos complejos con el modo autónomo en webs que no se hayan probado, y corregir lo que falle por el camino. Los parches, conforme estén.

**Lo último que se ha hecho para cargar más rápido:**

| Parche | Qué | Medido |
|---|---|---|
| 1101 | enviar, cerrar y preguntar nombres sin parar el navegador; 32 conexiones | en QEMU a 60 ms, una página con 60 imágenes: de 9,7 a 1,3-1,9 s |
| 1104 | cifrado de las conexiones más barato y abiertas por adelantado | de unos 13 ms de cálculo por conexión a 1-2 |
| 1105 | caché como la de los demás navegadores | segunda visita: de 55 peticiones a 12 |
| 1108 | el motor ya no espera al escritorio por cada trozo de memoria; la WiFi no tira tramas; repeticiones más rápidas | El Mundo en QEMU con 4 núcleos: de 8016 esperas a 329 |
| 1110 | la WiFi manda antes lo urgente y junta los acuses; 64 preguntas de nombres a la vez; segundo servidor de nombres | en un simulador de radio: de 0,9 a 0,7 s sin vecinos; de 6,8 a 2,0 s con seis |
| 1111 | `fetch` usa la caché, y ya no recibe un 304 vacío al volver a una web (fallo del 1105) | igual que Chrome en 19 casos, también en lo que se pide al servidor |

**Lo que dijo el informe con el 1108 y el 1109 puestos** (25-12, 14:30): el motor ya no espera al núcleo 0 (páginas: 10 a 180 ms por web) y trabaja menos que antes, pero las webs tardaron más. La red iba
a unos 3-5 Mbit/s entre todas las conexiones, los nombres tardaban medio segundo y la WiFi tiró 16 tramas en Marca. El mismo motor, con buena red, pinta YouTube en 2 s. El 1110 es la respuesta a eso.

**Sin comprobar en el T480s:** el 1110. QEMU no emula esa tarjeta, así que lo de la WiFi está medido en un simulador (`tests/test_aire_1110.c`), no en el equipo.

**Lo primero que hay que pedir al autor**, con el 1110 puesto. Dos informes, para saber si la cola nueva es la que manda. El primero, recién abierto el navegador:

```
navegador diagnostico marca.com elmundo.es youtube.com idealo.es
```

Al acabar, **cerrar la ventana del navegador** (así el segundo no aprovecha lo ya bajado) y:

```
cp /usuario/Descargas/diagnostico_web.txt /usuario/Descargas/diagnostico_cola_nueva.txt
wifi cola off
navegador diagnostico marca.com elmundo.es youtube.com idealo.es
```

`wifi cola on`, o reiniciar, vuelve a la cola nueva.

Sus medidas, para comparar (se empieza a ver / carga completa / motor trabajando):

| Web | Con el 1104 | Con el 1109 |
|---|---|---|
| marca.com | 0,50 s / 4,7 s / 2,8 s | 2,8 s / 6,6 s / 2,6 s |
| elmundo.es | 0,34 s / 2,7 s / 1,3 s | 1,8 s / 5,1 s / 1,6 s |
| youtube.com | 2,4 s / 1,7 s / 4,6 s | no llegó a pintarse en 9,7 s |
| idealo.es | 0,41 s / 3,3 s / 6,1 s | 0,9 s / 5,6 s / 5,0 s |

Cómo leer los renglones de red del informe:

- `Servidor de nombres: media, la peor`. Es lo que tarda él. Si es alto y `WiFi` va bien, el problema es el router o el operador. Si es bajo pero `nombres (DNS)` es alto, es el motor, que tarda en mirarlo.
- `WiFi ...`: si `recibe a` es bajo o la señal pasa de -70 dBm, es la radio. `huecos de 100 ms` son tramas que no llegaron: cada una para esa conexión. `de golpe hasta N` cerca de 248: la tarjeta se
  quedó sin sitio porque el núcleo 0 tardó en mirar (`tras ... ms sin mirar`); entonces hay que atender la tarjeta más a menudo mientras se carga. `la que más esperó`: lo que se atasca al enviar.
- `al recibir: desordenados`: muchos, con la WiFi bien, es pérdida en la línea.
- `Espera al núcleo 0: páginas N (ms); llamadas (número x veces, ms); a X MHz`. Si las páginas cuestan mucho, subir `PF_TRAMO` (`usermode.c`). Si cuestan las llamadas, juntar las de red (23 mirar,
  25 recibir, 28 avisar). La 3 es dormir y la 27 esperar trabajo: no son coste.

**Después, por orden:**

1. Lo que digan esos informes. El motor en sí va parecido a Chrome en el banco con las mismas webs grabadas; la diferencia estaba en lo que esperaba.
2. Si la WiFi sigue siendo el freno: enviar en paquetes (A-MPDU), que es lo que hacen los demás sistemas. Es un cambio grande en `iwl.c`.
3. Propiedades CSS que quedan: `direction`, `word-spacing`, `tab-size` (hoy un tabulador son cuatro espacios, sin alinear), `transform-style`, `writing-mode`, `hyphens`, `scrollbar-gutter`. Las del
   subrayado y `caret-color` están en el 1112.
4. `pixelcounter.marca.com` y `pixelcounter.elmundo.es`: **no hay nada que arreglar**. Esos servidores firman el saludo con SHA-1 y OpenSSL también lo rechaza.
5. Encargos con el modo autónomo. **Terminados:** Steam (precio, opiniones y requisitos de un juego) y OpenStreetMap (ruta Toledo-Cuenca). **A medias:** Museo del Prado (buscar «Las Hilanderas»:
   sala, año y medidas; horario y precio). **Por probar:** lichess, boe.es, ine.es, xe.com, flixbus, justwatch, webs de recetas. Al modelo le vendría bien una acción para buscar un texto en la
   página, en vez de bajar muchas veces.

**Webs que piden demostrar que se es una persona o bloquean lo automático** (no se prueban ni se rodean): Fnac, Leroy Merlin, Zara, Decathlon, Tripadvisor, PcComponentes, Media Markt,
Skyscanner, El País, Milanuncios, InfoJobs, Amazon, IMDb, GitHub, Booking, eBay, BlaBlaCar, Google y Wikipedia (demasiadas peticiones). El Tiempo pide pagar o aceptar.

**Error de JavaScript que no es de SOMA:** El Mundo usa `navigator.userAgentData`, que Safari y Firefox tampoco tienen (`leyendo 'mobile'`).

**Un fallo sin explicar:** al publicar el 1107 y el 1108, el arranque en QEMU del Mac del autor se quedó una vez en la etapa 4 de 13 (APIC). No se ha podido repetir: 57 arranques bien con gcc 12
y 13, 19 de ellos con la máquina ocupada, y esos parches no tocan esa etapa. La prueba cortaba a los 30 s aunque se le pidieran 90, y pudo ser solo eso, pero no está demostrado. Desde el 1109
espera lo que se le pide, repite una vez y dice en qué etapa y en qué segundo se quedó. **Si vuelve a salir «AVISO - el primer intento» en la etapa 4, es un cuelgue de verdad**: empezar por
`apic_system_start` (`apic.c`), que espera 30 ms con el TSC sin calibrar.

**Lo que ha fallado al trabajar así, para no repetirlo:** el 1101 no enlazaba en el Mac, el 1102 dejó otra prueba sin enlazar y el 1103 rompió una prueba que solo salió en la batería completa. Los
tres se habrían visto pasando `python3 tools/github_check.py` entero y `python3 tools/pruebas_rapidas.py` antes de entregar, como manda `CLAUDE.md`. Mejor menos parches y comprobados que
muchos seguidos.

`NAVEGADOR.md` cuenta los primeros parches y está anticuado en lo que admite; lo vigente es este archivo y el `CHANGELOG.md`.

## Qué va

- **Comparadas con Chrome y sin diferencias grandes:** El Mundo, Marca, Expansión, RTVE, MSN, Correos, Renfe, AEMET, Booking,
  Pinterest, Wikipedia, IKEA, y las pantallas de entrada de Instagram, Facebook, Threads, X, LinkedIn, Spotify y Netflix.
- **YouTube:** la portada carga y arranca en unos 0,75 s en el banco.
- **Vídeo:** mandos propios, varias calidades (MediaSource), pantalla completa y subtítulos (1032, 1037 y 1039).
- **Por dentro:** HTTP/2, TLS 1.3 con cifrado por hardware y TLS 1.2 para quien no tenga más, módulos, WebAssembly, workers,
  WebSocket, canvas 2D, tipos de letra de la web, descargas, animaciones.

## Qué falta, por orden de provecho

1. **Pintar solo lo que cambia.** Recolocar ya va por trozos (1036) y los estilos también (994 y 1038), pero un cambio repinta las tiras
   enteras que toca. Entrada: `wl_retocada` en `web_repinta.inc` y las tiras del compositor (1033).
2. **JavaScript**: es lo que manda en las webs pesadas, aunque el 1038 lo bajó entre un 24 y un 30 %. Medir con `tools/banco_web/perfil.py`.
3. **Medidas con fracciones.** La colocación trabaja en puntos enteros y Chrome en fracciones: textos y columnas bailan un punto.
4. **TikTok**: la barra lateral se queda a medias (`a.init is not a function`).
5. **Zalando** responde que el navegador no es compatible: lo decide su servidor por el nombre. Falta decidir si se cambia el nombre.
6. **Rejillas**: un elemento absoluto con `grid-column` se coloca respecto a toda la rejilla y no a su celda.
7. **Datos de las webs** (`indexedDB`): se pierden al cerrar el navegador.
8. **Formatos y piezas grandes**: AVIF, JPEG XL, WebGL y las páginas con juegos de caracteres antiguos no latinos.
9. **TLS 1.2 con AES-256** y certificados P-384 en servidores que no aceptan otra cosa.

**Fuera de alcance:** música y vídeo con protección de copia (DRM): necesita un componente cerrado con licencia.

**Sin comprobar:** la página de un vídeo de YouTube, Google, Reddit, AliExpress, El País, Idealista, Media Markt y PcComponentes. Piden
demostrar que se es una persona, así que no se prueban con herramientas automáticas: hay que abrirlas a mano en el equipo.

## Los modos asistido y autónomo

Hechos en los parches 1021 a 1025. El diseño, lo que protege y lo que falta están en [`NAVEGADOR_MODOS.md`](NAVEGADOR_MODOS.md).

Vistos al probarlos y sin arreglar:

- **Tabla con barras de Wikipedia** (Lynx pardinus, «Número total de linces»): se pinta encima de la foto que flota a su derecha, y sus números, que van en cajas colocadas, no salen al copiar ni en el texto que lee SOMA.
- **`document.activeElement`** con el foco dentro de un componente: Chrome da el componente.

## Cómo se trabaja

| Para | Orden |
|---|---|
| Compilar el motor para Linux (con `SAN=1`, vigilando la memoria) | `sh tools/banco_web/motor.sh` |
| Todas las páginas de prueba (con `--chrome`, también en Chrome) | `python3 tests/test_motor_web_959.py [filtro]` |
| Ver una web en SOMA y en Chrome, lado a lado | `sh tools/banco_web/frente_a_chrome.sh foto URL` |
| Comparar lo que da una expresión de JavaScript | `sh tools/banco_web/frente_a_chrome.sh js URL "expresión"` |
| Saber qué estilos difieren en un elemento | `sh tools/banco_web/frente_a_chrome.sh estilo URL "elemento"` |
| Abrir webs de verdad en QEMU desde una sesión | `tools/banco_web/red_sesion.py` (lo explica al principio) |
| Ver cómo maneja una web tu modelo (o tú, contestando por él) | `python3 tools/banco_web/agente.py URL "encargo"` · `tools/banco_web/modelo_a_mano.py` |
| Pruebas que puede romper lo cambiado | `python3 tools/pruebas_rapidas.py --cambios HEAD` |

El método que mejor ha ido: abrir una web, mirar la foto doble, buscar el primer elemento que difiere, reducirlo a una página de diez
líneas, arreglarlo y guardar esas líneas en `tests/web/NNN_*.html`.

## Antes de entregar una tanda

Además de lo que dice `CLAUDE.md` para cada parche, una vez por tanda, sobre una copia limpia con todos aplicados:

```sh
make ci-rapido
make ARCH=x86_64 WERROR=1
make ARCH=x86_64 sbx-check
make ARCH=x86_64 sbx-check-np
make ARCH=x86_64 soak-check
```

En la tanda del 1002 al 1017 esto sacó fallos que las comprobaciones de cada parche no vieron: el FontFace de `jsrun` (1014), una prueba
que no compilaba (1015) y la pila de un hilo del núcleo (1016). Desde el 1020, `--cambios` elige también las pruebas que se lanzan con
`make objetivo`, que era el hueco por el que se colaron los dos primeros.

## Permisos del autor en archivos protegidos

Dados el 22 y el 23 de diciembre de 2026 para el navegador: `web_net.c`, `web_page.c`, `websvc.c`, `web_r3.c`, `web_r3.h`,
`web_r3_abi.h`; `tls13.c` y `tls13.h` para HTTP/2 y TLS 1.2; `tlscrypto.c` para el cifrado por hardware. Los demás archivos protegidos
siguen necesitando preguntar antes.

El 25 de diciembre dio permiso para cualquier archivo, pero solo para aquella sesión: en una nueva hay que volver a preguntar.
