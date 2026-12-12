# Parche 717 — Revisión desde el punto de vista del usuario

Marcador: `SOMA_717_REVISION_USUARIO`

Después de los parches 714–716 se ha usado SOMA como lo usaría un jugador: abrir la Juegoteca, cambiar de consola,
buscar, abrir fichas, descargar carátulas, jugar con cada filtro de imagen y medir cuánto tarda cada emulador por cuadro.
Este parche recoge lo que se ha encontrado y corregido.

## Juegoteca

- **«Mis juegos»**, una vista nueva arriba del todo en la barra lateral, con solo los juegos de los que hay ROM. Con
  catálogos de miles de juegos, «Todos los juegos» deja lo tuyo perdido entre lo que no tienes; por eso, en cuanto se
  encuentran ROM en las carpetas, la Juegoteca se abre en «Mis juegos» (si no se ha elegido otra vista antes). La franja
  «Seguir jugando» también sale ahí.
- **Las cuentas de la barra lateral** («tienes / hay» de cada consola) se calculaban en cada repintado recorriendo los
  casi 13 000 juegos por cada consola: ahora se calculan una vez, al rehacer la lista, y se guardan. Van alineadas a la
  derecha y los nombres largos se cortan con puntos suspensivos en vez de montarse sobre la cuenta.
- **Carátulas**: el índice de carátulas encontradas guarda, para cada juego del catálogo, cuál es la suya. Antes cada
  tarjeta comparaba su nombre con todas las carátulas del disco en cada repintado; con miles de carátulas descargadas
  la cuadrícula iba a tirones. Si el juego no está en el índice se sigue buscando por nombre, como antes.
- La prueba de carátulas (698) esperaba que la descarga adivinase el nombre de libretro; desde el 714 el catálogo ya
  trae el nombre exacto y no hace falta adivinar. La prueba comprueba ahora eso: una sola petición, con el nombre exacto.

## Filtros de imagen (más rápidos)

Medidos en el anfitrión con `-O2`, a 1280×960, desde una imagen de 320×224 (ms por cuadro, antes → ahora):

| Filtro    | Antes | Ahora |
|-----------|------:|------:|
| Nítida    | 0,75  | 0,36  |
| Suave     | 4,92  | 2,01  |
| Líneas    | 1,06  | 0,58  |
| CRT       | 8,16  | 7,95  |
| LCD       | 1,96  | 0,90  |
| Píxel art | 3,91  | 1,07  |

- Las columnas de origen (la más cercana, las dos de la mezcla y su peso) se calculan una vez por tamaño en `tablas()`
  y no en cada punto.
- **Suave** mezcla primero en vertical una fila de origen (que se reutiliza mientras las filas de salida caen en la misma)
  y luego hace una sola mezcla por punto.
- **LCD** sabe de antemano en qué columnas va la rejilla.
- **Píxel art** calcula su muestreo final una vez por cuadro, no una división de 64 bits por punto.
- **CRT** usa productos de 32 bits (caben) y un contador en lugar del módulo para la máscara de apertura; sigue siendo el
  filtro más caro, porque la curvatura obliga a calcular cada punto.

## Emuladores: velocidad

Medido en el anfitrión con `-O2` (ms por cuadro): Master System 0,42 · NES 1,22 · Super Nintendo 1,18 · Atari 2600 0,44 ·
SG-1000 0,16 · PC Engine 0,49 · Game Boy 0,32 · Atari 7800 0,12 · WonderSwan 0,31 · Game Boy Advance 0,84 · 32X 1,56 ·
Lynx 0,12 · Neo Geo Pocket Color 0,37 · Neo Geo CD 0,50 · Mega-CD 1,53. Todos van sobrados en hardware real (un cuadro
dura 16,7 ms). En QEMU sin aceleración la NES es la más lenta (~21 cuadros por segundo), porque su PPU se emula punto a
punto; es un límite del emulador por software, no del núcleo.

## Fuentes en el disco

`test_srcfs_pack` fallaba desde el 714–716: la imagen de x86_64 tiene ya 1041 fuentes y el índice de la región antigua del
disco admite 1023. El empaquetador cortaba la lista por orden alfabético, así que se quedaba fuera código de `user/`
(wavplay, zdec, websvc…). Ahora, si no caben todas, ceden primero las tablas de datos (fuentes tipográficas, iconos), y el
catálogo generado de la Juegoteca (`apps/juegoteca_datos.h`, 1,9 MB) pasa a ser también una tabla de datos que puede ceder. El
código entra siempre. Esa región solo la usan los discos antiguos: desde el 607, las fuentes viajan completas en el módulo
de arranque.

## Pruebas

- `test_mdapp_372` (vista «Mis juegos» y cuentas de la barra), `test_filtro_695`, `test_caratula_698` (ajustada), `test_srcfs_pack` (ajustada), `test_juegoteca_696` y la prueba en QEMU (188 de 188)
  (`prueba_consolas_577`).
