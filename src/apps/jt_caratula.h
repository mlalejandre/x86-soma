/* SOMA_698_CARATULAS: las caratulas de la Juegoteca.
 *  - Donde estan: en carpetas que se llamen caratulas (o covers, boxart, Named_Boxarts, portadas...) dentro de las de las ROM
 *    (/modelos/roms/caratulas/megadrive/, /usuario/roms/caratulas/<consola>/ ...), o al lado de la ROM con su mismo nombre
 *    (Sonic.md y Sonic.png). Cada imagen se reconoce por su nombre como las ROM (jt_busca: No-Intro, GoodTools, MAME, otros
 *    nombres) y por la carpeta de su consola (jt_consola_por_carpeta).
 *  - Se decodifican FUERA del nucleo: las ops de md_app llevan los bytes al proceso imgdec de ring 3 (PNG, JPEG, WebP, GIF). Aqui
 *    solo se reducen los pixeles ya decodificados al tamano de la tarjeta (media por areas) y se guardan en una cache con LRU que
 *    nunca saca lo que se esta pintando en el cuadro actual.
 *  - Todo lo lento (leer, decodificar, descargar) lo hace jtc_trabaja() en un hilo aparte: la ventana pide y sigue pintando la
 *    caratula generada hasta que llega la de verdad.
 *  - Descarga, solo si la pides (boton o orden): libretro-thumbnails (thumbnails.libretro.com/<sistema>/Named_Boxarts/<nombre>.png),
 *    por netsvc (ring 3). Se guarda en /usuario/roms/caratulas/<consola>/ solo si es un PNG que imgdec sabe decodificar.
 *  - SOMA_760_CARATULAS_YA: un ALBUM: todas las tarjetas ya hechas, a su tamano exacto, en un solo archivo (<prefijo>.alb) con su
 *    indice (<prefijo>.idx, que se lee una vez). Antes, cada miniatura era un archivo suelto y cada caratula costaba varias busquedas
 *    en carpetas de miles de archivos (en el exFAT del pendrive, recorriendolas sector a sector): unos 0,7 s por fila al desplazar.
 *    Ahora, una lectura. La cache en memoria crece con la RAM (jtc_pon_memoria) y la ventana pide por adelantado las filas de
 *    alrededor y, en reposo, el resto de la lista (jtc_precarga): al desplazar, las caratulas ya estan.
 * El modulo es puro (sin sistema: todo por las ops) y se prueba en el anfitrion: tests/test_caratula_698.c. */
#ifndef SOMA_JT_CARATULA_H
#define SOMA_JT_CARATULA_H
#include <stdint.h>

#define JTC_MAX     32768                   /* caratulas en el indice (SOMA_739: miles de juegos; antes 8192; SOMA_834: 32768, el tope de los indices de 16 bits) */
#define JTC_CACHE   80                      /* imagenes ya reducidas en memoria (sin jtc_pon_memoria) */
#define JTC_CACHE_MAX 2048                  /* SOMA_760_CARATULAS_YA: con jtc_pon_memoria, hasta estas */
#define JTC_DMAX    2048                    /* descargas en cola al empezar (SOMA_834: crece hasta JTC_DMAX_TOPE) */
#define JTC_DMAX_TOPE 32768                 /* SOMA_834_CARATULAS_TODAS: una consola con miles de juegos cabe entera */
#define JTC_ARCHIVO_MAX (8u << 20)          /* imagen mas grande que se lee */
enum { JTC_NADA = 0, JTC_PIDE, JTC_LISTA, JTC_MAL, JTC_HACIENDO };   /* SOMA_739: HACIENDO = un hilo la esta preparando */

struct jtc_ops {
    int64_t (*tam)(const char *ruta);                                              /* -1 si no existe */
    int     (*trozo)(const char *ruta, uint64_t off, uint8_t *b, uint32_t n);      /* 0 = bien */
    /* decodifica en ring 3 (imgdec) sin bajar de maxw x maxh: pixeles ARGB que se liberan con libera_img. 0 = bien */
    int     (*decodifica)(const uint8_t *d, uint32_t n, int maxw, int maxh, uint32_t **px, int *w, int *h);
    void    (*libera_img)(uint32_t *px);
    int     (*descarga)(const char *url, uint8_t **d, uint32_t *n);                /* 0 = 200 con cuerpo (se libera con libera); -1 no esta;
                                                                                     * SOMA_725: -2 sin conexion con ese servidor */
    int     (*escribe)(const char *ruta, const uint8_t *d, uint32_t n);            /* 0 = bien */
    int     (*carpeta)(const char *ruta);                                          /* crea la carpeta (si ya esta, bien) */
    void   *(*reserva)(uint32_t n);
    void    (*libera)(void *p);
    void    (*cierra)(void);                                                       /* el cerrojo de la cache y de las colas */
    void    (*abre)(void);
    int     (*anade)(const char *ruta, const uint8_t *d, uint32_t n);              /* SOMA_760: al final del archivo (lo crea). 0 = bien */
    void    (*espera)(uint32_t ms);                                                /* SOMA_834: dormir el hilo de descargas (0 = no se espera) */
};
void jtc_pon_ops(const struct jtc_ops *o);
void jtc_pon_roms(const char *dir);
/* SOMA_739_RAPIDO: la carpeta de las miniaturas (una version pequena de cada caratula, en RGB565, sin decodificar nada: se lee y se
 * pinta). Se hace la primera vez que se pinta una caratula en una tarjeta; "" = sin miniaturas */
void jtc_pon_miniaturas(const char *dir);
#define JTC_MINI_W 200
#define JTC_MINI_H 280
uint32_t jtc_miniaturas_hechas(void);                   /* las que se han escrito (pruebas) */
uint32_t jtc_miniaturas_leidas(void);                   /* las que se han usado */
/* SOMA_760_CARATULAS_YA: el album (<prefijo>.alb y <prefijo>.idx; "" = sin album, como antes), la memoria para la cache, y pedir
 * una caratula sin pintarla: prio 1 = cerca de lo que se ve (puede sacar de la cache lo que lleva rato sin pintarse), 0 = en reposo
 * (solo si hay sitio libre). Lo que se ve (jtc_imagen) va siempre antes. */
void jtc_pon_album(const char *prefijo);
void jtc_pon_memoria(uint64_t bytes);
void jtc_precarga(int i, int w, int h, int prio);
int  jtc_album_n(void);                                  /* tarjetas en el album (cargado) */
int  jtc_cache_cabe(void);                               /* cuantas caben en la cache */
void jtc_olvida(const char *ruta);                       /* SOMA reescribio esa caratula en el mismo sitio: que no salga la vieja */
void jtc_album_vacia(void);                              /* el album, de cero (cambiaron por fuera de SOMA con el mismo nombre) */
#define JTC_ALB_MAX 32768                    /* SOMA_732_ROMS_UNA: la carpeta de ROM (por omision /usuario/roms) */
const char *jtc_carpeta_roms(void);
/* SOMA_732_CARATULA_MANUAL: las que elige el jugador, en <roms>/caratulas/mias/<consola>/<nombre>.<ext>: ganan a las demas */
int  jtc_es_mia_ruta(const char *ruta);
int  jtc_es_mia(int i);

/* el indice (lo llena la busqueda de ROM de md_app, que ya recorre las carpetas) */
void jtc_vacia(void);
int  jtc_es_imagen(const char *ruta);
int  jtc_en_carpeta(const char *ruta);                 /* alguna carpeta de la ruta es de caratulas (caratulas, covers, boxart...) */
int  jtc_anade(const char *ruta, int forzar);          /* forzar = aunque no este en una carpeta de caratulas. 1 si entra */
int  jtc_n(void);
const char *jtc_ruta(int i);
uint32_t jtc_version(void);                            /* cambia al vaciar o anadir: la ventana vuelve a buscar */
/* la caratula de un juego (cat del catalogo o -1) o de una ROM (su ruta, o 0): indice o -1. Mira tambien al lado de la ROM */
int  jtc_busca(int consola, int cat, const char *rom);

/* las imagenes: no bloquea. 0 = aun no (o no se puede); si esta, sus pixeles (iw x ih, ya encajados en w x h) */
void jtc_cuadro(void);                                 /* al empezar a pintar: lo que se use desde aqui no se saca de la cache */
const uint32_t *jtc_imagen(int i, int w, int h, int *iw, int *ih);
int  jtc_estado(int i, int w, int h);
int  jtc_pendiente(void);                              /* hay trabajo para jtc_trabaja */
int  jtc_trabaja(void);                                /* una tarea (leer y decodificar, o una descarga): 1 si hizo algo */
int  jtc_nuevo(void);                                  /* 1 (una vez) si llego algo que pintar */
int  jtc_hay_nuevo(void);                              /* SOMA_802: lo mismo, sin gastarlo */

/* descargas de libretro-thumbnails */
int  jtc_descarga_pide(int consola, int cat, const char *rom, const char *titulo);   /* 1 si entra en la cola */
void jtc_descarga_estado(int *hechas, int *total, int *bien);
int  jtc_descarga_sin_red(void);                       /* SOMA_725_CONSOLAS_REVISION: 1 si en la tanda no respondio ningun servidor */
void jtc_lado_en_disco(int on);                         /* SOMA_737_LISTA_ROMS: 0 = al pintar no se mira el disco (lo hace la busqueda) */
int  jtc_lado_de(const char *rom, char *o, uint32_t cap); /* SOMA_737: la imagen al lado de la ROM, mirando el disco; 1 si esta */
int  jtc_descarga_en_alterna(void);                    /* SOMA_737_CARATULAS_GUARDAR: las que se guardaron en /usuario/caratulas */
int  jtc_descarga_no_guardadas(void);                 /* SOMA_735_CARATULAS: las bajadas que no se pudieron guardar en la tanda */
/* SOMA_725: la direccion en una fuente: 0 thumbnails.libretro.com, 1 el mismo repositorio en GitHub (raw.githubusercontent.com) */
int  jtc_url_en(int consola, const char *nombre, int fuente, char *o, uint32_t cap);
void jtc_descarga_cancela(void);
void jtc_nombre_libretro(const char *s, char *o, uint32_t cap);    /* los caracteres que libretro no admite en un nombre de archivo, a _ */
int  jtc_url(int consola, const char *nombre, char *o, uint32_t cap);   /* 0 si la consola no tiene carpeta */
/* reducir y encajar */
void jtc_encaja(int sw, int sh, int w, int h, int *dw, int *dh);
void jtc_escala(const uint32_t *src, int sw, int sh, uint32_t *dst, int dw, int dh);
#endif
