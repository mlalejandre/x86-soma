# Parche 725 — Consolas: lo que encontró el usuario

Marcador: `SOMA_725_CONSOLAS_REVISION`

## «Crear juego» abre Crear con IA, con Mega Drive

Antes, el botón creaba el juego de ejemplo y lo abría en el editor. Ahora abre el Programador en la pestaña **Crear con IA**,
con el lenguaje **Mega Drive** ya elegido, al lado de SOMA-LANG, Python, C, JavaScript y HTML. Así un juego se pide como
cualquier otro programa.

- **Con Mega Drive elegido:**
  - el programa nuevo va a `/usuario/roms/megadrive/<nombre>.py`, donde lo ve la Juegoteca;
  - las **Ideas** son juegos de la consola: naves, plataformas, Pong, serpiente, laberinto, ladrillos, carreras y esquivar;
  - el ejemplo del cuadro de texto también es de la consola.
- **Al generar**, la IA recibe la referencia del Python de la Mega Drive (parche 723) y cada versión se comprueba con su
  compilador.
- **Después**, **Probar** lo juega en Consolas y **Abrir en el editor** lo deja retocar.
- **Desde Consolas:**
  - `megadrive crea [nombre]` sigue creando el juego de ejemplo y lo abre en el editor;
  - el botón **Editar** de la ficha de un juego `.py` también lo abre en el editor.

Funciones nuevas en `coder_app.c`:
- `coder_app_crear_md()` deja la petición; se aplica al abrir o al pintar la ventana.
- `cdr_base()` da la carpeta de la consola cuando el lenguaje es Mega Drive.

## Carátulas: «No se encontró ninguna carátula»

El mensaje no distinguía entre «no hay red», «el servidor no nos deja» y «no existe esa carátula». Además, si
`thumbnails.libretro.com` fallaba (por la red, el certificado o porque rechaza al cliente), no había otro sitio donde mirar.

- **Segunda fuente.** El mismo archivo está en GitHub, en un repositorio por consola:
  `raw.githubusercontent.com/libretro-thumbnails/<Consola_con_guiones_bajos>/master/Named_Boxarts/...`. Están comprobados los
  23 repositorios de las consolas de SOMA, todos con la rama `master`.
- **Cuándo se cambia de fuente.** `jc_desc` devuelve -2 cuando un servidor no contesta, falla (5xx) o no deja (403, 429). Entonces
  se prueba el otro y, en esa tanda, se empieza por el que contesta. Un -1 (la imagen no existe) no hace probar el otro, porque
  los dos tienen los mismos archivos.
- **Sin ninguno de los dos**, la tanda no prueba más nombres y avisa: «No hay conexión con los servidores de carátulas (libretro
  y GitHub)».
- **Si hay conexión pero no hay imagen**, el aviso dice que ese juego no tiene carátula en libretro-thumbnails (o que la ROM no
  tiene el nombre de No-Intro) y que se puede poner una propia.

## El corte vertical en los juegos

El cuadro llega del proceso de la consola (ring 3) en orden. Lo que se ve es un **desgarro** («tearing»): SOMA copiaba el
cuadro a la tarjeta gráfica sin mirar dónde iba el barrido del monitor. Si la copia caía a mitad, la parte de arriba era del
cuadro nuevo y la de abajo del anterior. Con scroll vertical se ve como un desajuste de un instante.

- **`fb_espera_retrazo()`** (`fb.c`) espera al retrazado vertical por el bit 3 del puerto VGA `3DA`.
  - La primera vez comprueba que el bit cambia de verdad. Sin VGA, o con su decodificación apagada, se lee `FF` siempre; entonces
    no espera nunca y todo queda como antes.
  - Si ya está en el retrazado, copia en el acto.
  - Espera como mucho un cuadro.
- **En la ventana de Consolas** se usa solo mientras se juega (`md_app_sincro()`).
- **AArch64**: no espera.

## Atari 7800

- **El modo de escritura de MARIA ya no se olvida.** Lo pone una cabecera de 5 bytes y sigue valiendo para las de 4 bytes, en esa
  línea y en las siguientes, hasta que otra cabecera de 5 bytes lo cambia. Antes volvía a 160A al empezar cada línea, así que los
  gráficos 160B o 320D dibujados con cabeceras cortas salían mal: colores y anchos equivocados.
- **Cartuchos SuperGame de 144 KB** (9 bancos): el banco 0 queda fijo en `4000` y el que se elige es uno más (elegir 0 da el 1).
  Antes salía el banco equivocado.

## SG-1000

La SG-1000 está bien de ritmo: 59,92 Hz y 801 muestras de sonido por cuadro, igual que la Master System, y emular un cuadro
cuesta 0,17 ms. La interrupción del TMS9918 se atiende como en la MSX. Hay dos motivos para que no se vea fina:

- el corte de pantalla de arriba, que también le afectaba;
- la consola no tiene scroll por hardware: los juegos mueven el fondo casilla a casilla, de 8 en 8 píxeles. Así era también en la
  consola original.

## La interfaz

- **Rueda del ratón.** Comprobada en QEMU: mueve la rejilla de la Juegoteca. Desde el parche 724 la barra también se arrastra y se
  pulsa.
- **Tarjetas sin carátula.** El título ya no pisa el género: las líneas se ajustan al alto de la tarjeta.
- **Ayuda de teclado** de la barra lateral, más corta («Flechas, Intro y Espacio.»).

## Pruebas

- **`test_mdapp_372`** (250):
  - «Crear juego» abre Crear con IA, no el editor, y lo dice;
  - `megadrive crea` sigue creando el ejemplo.
- **`test_caratula_698`** (+5):
  - la dirección de GitHub;
  - con libretro caído, la carátula llega de GitHub;
  - en la tanda siguiente se empieza por GitHub;
  - sin ningún servidor, se avisa y no se prueban más nombres.
- **`test_a78_708`** (+10):
  - el modo de escritura sigue en la cabecera de 4 bytes y en la línea siguiente, y se reinicia con la consola;
  - el mapa de 144 KB, y el de 128 KB como antes.
- **QEMU**:
  - md, md718, sms, sg, a78 y mdpy (`prueba_consolas_577`): 53 de 53, con la espera al retrazado en marcha;
  - pulsar «Crear juego» con el ratón abre Crear con IA con Mega Drive y sus ideas;
  - la rueda mueve la rejilla.
