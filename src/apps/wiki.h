#ifndef SOMA_WIKI_H
#define SOMA_WIKI_H
/* SOMA_438_WIKIPEDIA: la Wikipedia en espanol sin conexion (archivo ZIM de Kiwix en /usuario/Wikipedia). Ver wiki.c */
#include <stdint.h>
#include "wiki_md.h"

#define WIKI_MAXIMG 24
struct wiki_img { int w, h; uint32_t *px; char ruta[WMD_IMG_RUTA]; int estado; };   /* estado 0 sin cargar, 1 lista, -1 no se pudo */
struct wiki_art {                              /* el articulo en pantalla (lo rellena el hilo "wiki") */
    char titulo[256], ruta[256]; char ns;
    char *md; uint32_t mdn;                    /* Markdown (imagenes como ![pie](zimg:N)) */
    struct wiki_img img[WIKI_MAXIMG]; int nimg;
    uint32_t ver;
};
struct wiki_estado {
    int abierta;                               /* hay una ZIM abierta */
    char archivo[128], titulo[96], fecha[16];  /* el archivo, el nombre de la coleccion y su fecha (AAAA-MM) */
    uint64_t tam; uint32_t articulos;
    int cargando; char err[160];
    char zim_aviso[200];                       /* SOMA_494: por que no se ha abierto ninguna (no hay .zim, o hay y no se puede abrir) */
    /* descarga y actualizacion */
    int bajando, comprobando; uint64_t bajado, total; char bajando_nombre[64], msg[200];
    struct wmd_var ofertas[3]; int nofertas; uint64_t ofertas_t;
    uint32_t ver;
};
void wiki_inicia(void);                        /* abre la ZIM mas reciente de /usuario/Wikipedia (si hay) */
void wiki_estado(struct wiki_estado *e);
int  wiki_disponible(void);
int  wiki_busca(const char *q, char titulos[][128], int max);            /* sugerencias por titulo */
int  wiki_abre(const char *titulo);            /* carga el articulo en segundo plano; 0 = en marcha */
int  wiki_abre_principal(void);
void wiki_bloquea(void);
void wiki_suelta(void);
const struct wiki_art *wiki_articulo(void);    /* con wiki_bloquea */
uint32_t wiki_texto(const char *titulo, char *out, uint32_t cap, char *tit_real, uint32_t tcap);   /* texto del articulo (sin imagenes) */
int  wiki_pregunta(const char *pregunta, char *out, uint32_t cap);      /* la IA responde con la Wikipedia local; 1 = respondio */
int  wiki_comprueba(void);                     /* mira en Kiwix que versiones hay (segundo plano) */
int  wiki_descarga(int variante);              /* 0 mini, 1 sin imagenes, 2 con imagenes; sigue donde se quedo */
void wiki_para_descarga(void);
int  wiki_cmd(const char *args, char *out, uint32_t cap);
#endif
