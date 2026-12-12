# Parche 698 — Juegoteca (3): las carátulas

<!-- SOMA_698_CARATULAS -->

Las tarjetas y la ficha de la Juegoteca enseñan la **carátula de verdad** de cada juego, si la tienes. Si no la tienes, sale la
que se genera con el color de la consola.

## De dónde salen

- **Tus carpetas.** Cualquier carpeta que se llame `caratulas` (o `covers`, `boxart`, `Named_Boxarts`, `portadas`,
  `thumbnails`) dentro de las carpetas donde Consolas busca ROM: `/modelos/roms/caratulas/megadrive/`,
  `/usuario/roms/caratulas/<consola>/`... Se mira hasta cuatro niveles dentro de ellas, así que vale copiar tal cual las
  carpetas de libretro (`Sega - Mega Drive - Genesis/Named_Boxarts/`).
- **Al lado de la ROM**, con su mismo nombre: `Sonic.md` y `Sonic.png`. Esta gana siempre.
- Formatos: PNG, JPEG y WebP.
- Cada imagen se reconoce como las ROM: por su nombre (No-Intro, GoodTools, MAME y los otros nombres de la enciclopedia) y por la
  carpeta de su consola, sea el nombre corto, el largo o el de libretro (`snes`, `Super Nintendo`,
  `Nintendo - Super Nintendo Entertainment System`...). Si la carpeta no dice la consola, vale para cualquiera.
- **Descarga, solo si la pides.** El botón *Descargar carátulas* de la barra lateral busca las que faltan en la lista que estás
  viendo (todas, una consola, tus favoritos...), y en la ficha de un juego sin carátula está *Buscar carátula*. Se piden a
  **libretro-thumbnails** (`thumbnails.libretro.com/<sistema>/Named_Boxarts/<nombre>.png`). Se prueba el nombre de la ficha
  (campo `caratula`, el exacto de No-Intro o MAME), el de tu ROM y el título con `(USA)`, `(USA, Europe)`, `(World)`,
  `(Europe)` y `(Japan)`. Lo que llega se guarda en `/usuario/roms/caratulas/<consola>/` solo si es un PNG que imgdec sabe
  decodificar. Mientras tanto, la barra lateral muestra el avance y se puede parar.

## Cómo está hecho (ring 3, sin bloquear)

- `src/apps/jt_caratula.[ch]`: el índice (hasta 1024 carátulas), la caché (80 imágenes ya reducidas, con LRU que nunca saca lo
  que se pinta en el cuadro actual) y las descargas. Es puro: todo lo del sistema le llega por unas *ops* desde `md_app.c`.
- Lo que viene de fuera se trata fuera del núcleo: los bytes de cada imagen van al proceso **imgdec (ring 3)**, que devuelve los
  píxeles, y las descargas van por **netsvc (ring 3)**. En el núcleo solo se reducen al tamaño de la tarjeta píxeles ya
  decodificados (media por áreas, con el alfa compuesto) y se recortan por el centro si la caja casi llena la tarjeta. En
  AArch64, que no tiene ring 3, decodifica el mismo código dentro del núcleo, como el resto del sistema.
- Lo lento (leer, decodificar, descargar) lo hace un **hilo aparte** (`consolas-caratulas`), que arranca cuando hay trabajo y se
  va a los tres segundos sin nada. La ventana nunca espera: pide la carátula, sigue pintando la generada y la cambia cuando
  llega. Primero se atiende la última pedida, que es la que se está viendo.
- La búsqueda de la carátula de cada ROM se guarda hasta que cambia el índice, y los nombres del catálogo se normalizan una
  sola vez (`jt_busca` ya no normaliza cientos de títulos por cada ROM).
- La lista de la Juegoteca se ordena por índices (mezcla estable) con las claves ya calculadas. Ya no se busca en tu colección
  dentro de cada comparación.
- `txc` y los recortes de la ventana ahora se anidan: un texto recortado ya no deja sin recorte la cuadrícula de carátulas.

## Orden

`megadrive caratulas` (cuántas hay y el avance de la descarga), `megadrive caratulas descarga [consola]` y `megadrive caratulas para`.

## Pruebas

- `test_caratula_698` (41): reconocer las carpetas, las de libretro, las de MAME y las de al lado de la ROM. También: encajar y
  reducir, que la ventana no decodifique (pide y sigue), que no se saque de la caché lo del cuadro actual, que una imagen rota
  no se reintente, las URL de libretro, las descargas (orden de los nombres, lo que no es PNG no se guarda), y cancelar.
- `test_mdapp_372` (94): la carátula de al lado de la ROM en la tarjeta, sin carátula en la ficha aparece *Buscar carátula*,
  *Descargar carátulas* en la vista de la Mega Drive, el aviso al acabar y la orden.
- QEMU: un PNG de verdad junto a la ROM (`-fw_cfg name=opt/soma/caratula,file=...` con `megadrive qemu`), decodificado en imgdec
  y pintado en la tarjeta. `prueba_consolas_577`: 64 de 64.
