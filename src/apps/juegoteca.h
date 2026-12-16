/* SOMA_696_JUEGOTECA: los datos de la Juegoteca de Consolas.
 *  - El catalogo (la enciclopedia): una ficha por consola y una por juego (anio, desarrolladora, editora, genero, jugadores, otros
 *    nombres, sinopsis y una curiosidad), escrito en src/apps/juegoteca/<consola>.txt y compilado por tools/juegoteca_gen.py: son datos
 *    de SOMA, no llegan de fuera. Estan aunque no tengas la ROM.
 *  - Reconocer una ROM: su nombre de archivo (o el titulo de su cabecera), normalizado (sin acentos, sin las etiquetas entre
 *    parentesis o corchetes de No-Intro y GoodTools, sin "the", con II = 2...), contra el titulo y los otros nombres del juego.
 *  - Tu coleccion: favorito, nota (0-10), estado (pendiente, jugando, terminado, completado, abandonado), minutos jugados, la
 *    ultima partida y tus notas, por juego (los del catalogo y tambien los tuyos que no estan). Se guarda en /etc/juegoteca.txt;
 *    al leerla se comprueba todo (tamanos, numeros) como cualquier archivo de configuracion.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_juegoteca_696.c). */
#ifndef SOMA_JUEGOTECA_H
#define SOMA_JUEGOTECA_H
#include <stdint.h>

enum { JT_MD = 0, JT_SMS, JT_GG, JT_NES, JT_SNES, JT_A26, JT_NG, JT_SG, JT_CV, JT_MSX, JT_PCE, JT_GB, JT_GBC, JT_A78, JT_WS, JT_WSC, JT_GBA, JT_32X, JT_LYNX, JT_NGP, JT_NGPC, JT_NGCD, JT_MCD, JT_CPC, JT_C64, JT_N };   /* SOMA_703: las nuevas, al final (las claves no cambian) */
enum { JE_NADA = 0, JE_PENDIENTE, JE_JUGANDO, JE_TERMINADO, JE_COMPLETO, JE_ABANDONADO, JE_N };
#define JT_SIN_NOTA 255
#define JT_MIO_MAX  4096                /* SOMA_739_RAPIDO: tu coleccion, con miles de juegos (antes 600) */
#define JT_NOTAS_MAX 600
#define JT_CLAVE_MAX 72
#define JT_CATALOGO_MAX 24576           /* SOMA_714_JUEGOTECA_COMPLETA: juegos del catalogo, como mucho (indices de 16 bits; SOMA_744: antes 16384) */

struct jt_ficha_consola {
    const char *clave, *nombre, *fabricante; int anio;
    const char *cpu, *sonido, *imagen, *ventas; uint32_t color;
    const char *resumen, *curiosidad;
    const char *libretro;                 /* SOMA_698: su carpeta en libretro-thumbnails ("Sega - Mega Drive - Genesis") */
};
struct jt_juego {
    int consola, anio;
    const char *titulo, *otros, *desarrolla, *edita, *genero, *jugadores, *sinopsis, *curiosidad;
    const char *caratula;                 /* SOMA_698: su nombre en libretro-thumbnails ("" = se prueba con el titulo) */
    int libre;                            /* SOMA_721_DESCARGAS: indice en los juegos libres (jt_libre), o -1 */
    const char *saga;                     /* SOMA_730_SINOPSIS: su franquicia (libretro o la ficha escrita; "" si no tiene) */
};
/* SOMA_721_DESCARGAS: un juego libre: de donde se descarga (fijado a un commit), su SHA-256 y su licencia (tools/juegoteca_libres.py) */
struct jt_libre { const char *licencia, *autor, *url, *imagen, *archivo, *sha256; uint32_t tam; };
const struct jt_libre *jt_libre(int i);                          /* 0 si no hay */
int  jt_n_libres(void);
struct jt_mio {
    char clave[JT_CLAVE_MAX];             /* "md:sonic the hedgehog" */
    uint8_t fav, nota, estado, usado;
    uint32_t minutos;
    int64_t ultima;                       /* minutos UTC desde 1970 de la ultima partida (0 = nunca) */
    char notas[JT_NOTAS_MAX];
    uint8_t fisico;                       /* SOMA_835_FISICO: lo tienes en fisico (cartucho, CD, caja), no solo en ROM */
    uint32_t compra;                      /* fecha de compra AAAAMMDD (0 = sin fecha) */
    int32_t precio;                       /* precio de compra en centimos (-1 = sin precio) */
};

/* el catalogo */
const struct jt_ficha_consola *jt_consola(int c);
int  jt_consola_por_nombre(const char *nombre_sistema);       /* el de emu_sis ("Mega Drive", "Neo Geo"...): JT_*, o -1 */
int  jt_n(void);
const struct jt_juego *jt_juego(int i);
int  jt_busca(int consola, const char *nombre);                 /* nombre de archivo o titulo: indice del juego, o -1 */
void jt_normaliza(const char *s, char *o, uint32_t cap);
int  jt_busca_caratula(int consola, const char *nombre);       /* SOMA_714: por su nombre en libretro-thumbnails: indice, o -1 */
const char *jt_carpeta_rom(int consola);                      /* SOMA_720_CARPETA_ROMS: "megadrive"... (0 si no hay) */
int  jt_consola_por_carpeta(const char *ruta);                 /* SOMA_698: "/x/caratulas/Sega - Game Gear/y.png" -> JT_GG; -1 */
void jt_clave(int consola, const char *titulo, char *o, uint32_t cap);
const char *jt_estado_nombre(int e);
/* SOMA_730_SINOPSIS: un resumen en castellano hecho con los datos del catalogo (genero, consola, quien lo hizo, anio, franquicia,
 * jugadores, otro nombre), para los juegos que todavia no tienen sinopsis escrita. Siempre escribe algo (al menos "X es un juego
 * para Y."); devuelve los bytes escritos. No sustituye a la sinopsis: la ficha lo pinta aparte y dice de donde sale. */
uint32_t jt_resumen(const struct jt_juego *j, char *o, uint32_t cap);
/* la coleccion */
struct jt_mio *jt_mio(const char *clave, int crea);             /* 0 si no esta (y crea = 0) o no cabe */
int  jt_mio_n(void);
struct jt_mio *jt_mio_i(int i);
void jt_col_vacia(void);
int  jt_col_lee(const char *t, uint32_t n);                     /* entradas leidas */
int  jt_col_mezcla(const char *t, uint32_t n);                  /* SOMA_854: sin vaciar: junta lo que llega con lo que hay */
uint32_t jt_col_escribe(char *o, uint32_t cap);                 /* bytes escritos (0 si no cabe) */
int  jt_col_sucia(void);
void jt_col_marca(void);
void jt_col_limpia(void);
/* SOMA_835_FISICO: tu coleccion en fisico. En su propio archivo (/etc/juegoteca_fisico.txt: "SOMA-JUEGOTECA-FISICO 1" y una linea
 * por juego: clave TAB AAAAMMDD TAB centimos TAB, 0 y -1 = sin dato), para que /etc/juegoteca.txt siga en su formato de siempre.
 * jt_fis_lee no vacia la coleccion: se lee despues de jt_col_lee. Fechas y precios se escriben como en Espana. */
int  jt_fis_lee(const char *t, uint32_t n);                     /* juegos leidos */
uint32_t jt_fis_escribe(char *o, uint32_t cap);                 /* bytes escritos (0 si no cabe) */
int  jt_fecha_lee(const char *s, uint32_t *aaaammdd);           /* "15/03/1993", "15-3-93", "1993-03-15" o "" (0). 1 = bien */
int  jt_precio_lee(const char *s, int32_t *centimos);           /* "49,95", "49.95 \342\202\254", "50" o "" (-1). 1 = bien */
void jt_fecha_txt(uint32_t aaaammdd, char *o, uint32_t cap);    /* "15/03/1993" ("" sin fecha) */
void jt_precio_txt(int32_t centimos, char *o, uint32_t cap);    /* "1.234,50 \342\202\254" ("" sin precio) */
int jt_rom_puntos(const char *nombre);                          /* SOMA_853_DUPLICADOS: entre varias ROM del mismo juego, la mejor (mas) */
#endif
