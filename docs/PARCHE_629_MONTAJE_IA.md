# Parche 629 — Montaje (8): el montaje automático con IA

<!-- SOMA_629_MONTAJE_IA -->

Octavo parche del editor de vídeo: **«SOMA, haz un montaje con los vídeos de ayer»**. SOMA busca el material, lo mira, escucha
la música y monta lo mejor, cortado al ritmo. Funciona sin modelo de lenguaje y sin red. **Necesita `make`.**

## Cómo se pide

- **Al agente**, por voz o escrito: «haz un montaje con los vídeos de ayer», «hazme un vídeo resumen de hoy de 30 segundos con
  música», «monta mis vídeos de esta semana en un minuto y medio, estilo cine», «crea un short vertical dinámico con los clips de
  anteayer y expórtalo», «un montaje tranquilo de las fotos del 5 de diciembre sin música», «…titulado "Verano en Cádiz"»,
  «…con la canción verano azul».
- En la ventana, botón **Automático**: cuándo (todo, hoy, ayer, esta semana, este mes), duración (30 s, 1 min, 2 min o lo que
  dé), estilo (auto, dinámico, tranquilo, cine, antiguo, B/N, alegre), formato (16:9, 9:16, 1:1) y música (sí o no).
- Orden: `montaje auto <frase>`, `montaje auto estado`, `montaje auto cancela`. La orden `montaje` ya la pueden usar los agentes.

## Qué hace (`src/apps/montaje_ia_core.c`, puro, y `src/apps/montaje_ia.c`)

1. **Entiende la petición** en castellano (con o sin tildes): cuándo (hoy, ayer, anteayer, esta semana, este mes, «el 5 de
   diciembre [de 2025]»), cuánto, estilo, formato, música (o una canción por su nombre), solo vídeos o solo fotos, título y si
   hay que exportarlo. Distingue lo que no es un montaje («qué es un montaje», «el montaje de un mueble», «un vídeo explicando…»).
2. **Busca** los vídeos y las fotos de esas fechas en Mi unidad (Vídeos, Imágenes —sin Capturas ni Dibujos—, Descargas) y en
   `/montaje` del almacén, por la fecha de cada archivo. Deja fuera lo exportado («Nombre 001.mp4») y las grabaciones de pantalla.
3. **Mira cada fotograma** (dos por segundo, a 96 px, el primer par de minutos de cada vídeo) con el decodificador aislado y les
   pone nota: exposición, contraste, nitidez y movimiento. Un fotograma negro o quemado no vale. Las fotos, igual.
4. **Escucha la música**: su envolvente, los comienzos de cada golpe, la autocorrelación (60–180 ppm) y un peine sobre toda la
   canción para afinar el pulso y la fase.
5. **Elige**: las mejores ventanas de cada vídeo (sin pisarse, evitando arranques y paradas, nunca por debajo del 60 % de lo
   mejor de ese vídeo), las fotos, más trozos a los vídeos largos, en el orden en que se grabaron, hasta la duración pedida.
   Con música, cada trozo dura un número entero de golpes (los cortes caen en el ritmo).
6. **Monta**: formato, encaje (llenar en vertical y cuadrado), transiciones y filtro según el estilo, el título en el centro
   («Ayer», «Hoy», «5 de diciembre» o el pedido), la música en bucle si hace falta, con atenuación bajo las voces, y el final con
   fundido. Lo guarda, abre la ventana y, si se pidió, lo exporta. Se puede deshacer con Ctrl+Z.
7. **Contesta** en una frase: «He montado 12 trozos de 5 vídeos y 3 fotos en 58 segundos, estilo dinámico, con «verano.mp3»
   cortado al ritmo (120 ppm). Está abierto en Montaje…».

Además: los avisos de la ventana salen ahora sobre el visor (la barra ya no tenía sitio) y `tools/bigfs.py put` acepta `--mtime`.

## Comprobado

| Prueba | Resultado |
|---|---|
| `tests/test_montaje_629.c` (en `make test`, con ASan): 13 peticiones y 12 que no lo son, la nota (negro, nítido, plano, movimiento), el pulso de 80 a 160 ppm con su fase, la elección (lo bueno de cada vídeo, orden, duración, golpes enteros, sin pisarse, sin trozos negros), el proyecto y 20 000 frases y 300 materiales al azar | 26 431 comprobaciones, 0 fallos |
| `tests/prueba_montaje_629.py` en QEMU, por el agente (`soma haz un montaje dinámico con los vídeos de ayer de 15 segundos con música`): un vídeo casi negro con 2,5 s buenos, otro bueno, uno de hoy, una foto y una música a 120 ppm | 10 de 10: lo entiende, oye 120 ppm, solo lo de ayer, del vídeo negro solo lo bueno, trozos de golpes enteros, música, transiciones dinámicas y título «Ayer» |
| `tests/prueba_montaje_624.py` y las pruebas del anfitrión 623 a 628 | siguen bien |
| `make ARCH=aarch64` | compila |
