#ifndef SOMA_WEB_SVG_H
#define SOMA_WEB_SVG_H
#include <stdint.h>
/* SOMA_979_SVG: los <svg> de una pagina. El dibujante (web_svg.inc, en web_img.c) no sabe de paginas: web_svgdom.inc le pasa los nodos y estas
 * funciones. Medidas en 16.16. */
#define SVG_OSCURO (1 << 30)                                             /* en fl de masc: letra oscura sobre claro */
struct svg_ganchos {
    int  (*ancho)(const char *t, uint32_t n, int px, int fl);              /* en 1/64 px */
    void (*masc)(uint8_t *m, int w, int h, int x, int base, const char *t, uint32_t n, int px, int fl);   /* el texto, en grises */
    void (*medidas)(int px, int fl, int *asc, int *desc);
    int  (*prop)(const void *dom, const char *nom, const char **v, int *vl);   /* 1 = la pone el CSS; 0 = no hay; -1 = mirar el atributo */
    void (*letra)(const void *dom, int *fs, int *fl, int *ls, int *pre);
    int  (*gira)(const void *dom, const int64_t caja[4], int64_t m[6]);     /* transform de CSS: 0 no hay; 1 hecho; 2 pide la caja del propio elemento */
    int  (*imagen)(void *ud, const char *url, const uint32_t **px, int *w, int *h, int *alfa);
};
extern struct svg_ganchos svg_g;
struct svg;
struct svg *svgd_abre(int nodos, int atributos, void *ud);
int  svgd_nodo(struct svg *S, int padre, const char *nombre, const void *dom);
void svgd_atr(struct svg *S, const char *k, const char *v);               /* del ultimo nodo puesto */
void svgd_texto(struct svg *S, int padre, const char *t, uint32_t n, const void *dom);
int  svgd_busca(const struct svg *S, const char *id, uint32_t n);
int  svgd_cuantos(const struct svg *S);
const void *svgd_dom(const struct svg *S, int n);
void svgd_cierra(struct svg *S);
/* de las unidades del dibujo a una caja de w x h: la matriz y el tamano de la vista en esas unidades. El nodo 0 es el <svg> */
void svgd_vista(struct svg *S, int w, int h, int64_t m[6], int64_t v[2]);
int  svgd_pinta(struct svg *S, uint32_t *px, int W, int H, int ox, int oy, const int64_t m[6], const int64_t v[2], uint32_t color);   /* px: ARGB ya multiplicado por su alfa */
/* SOMA_1306_FIGURAS: una cosa pintada: lo que es (h) y donde (pixeles) */
struct svgd_dib { uint64_t h; int32_t x0, y0, x1, y1; };
int svgd_apunta(struct svg *S, int W, int H, int ox, int oy, const int64_t m[6], const int64_t v[2], uint32_t color, struct svgd_dib **d, int *n);
int svgd_pinta_zona(struct svg *S, uint32_t *px, int W, int H, int ox, int oy, const int64_t m[6], const int64_t v[2], uint32_t color, const int32_t z[4]);
int  svgd_toca(struct svg *S, const int64_t m[6], const int64_t v[2], int64_t x, int64_t y);      /* que nodo hay ahi, o -1 */
int  svgd_mide(struct svg *S, int n, const int64_t v[2], int64_t caja[4]);                        /* x0, y0, x1, y1 en las unidades del nodo */
void svgd_matriz(struct svg *S, int n, const int64_t v[2], int64_t m[6]);                         /* de las unidades de n a las del <svg> */
int64_t svgd_largo(struct svg *S, int n, const int64_t v[2], int64_t en, int64_t p[2]);           /* largo del camino; p: el punto que hay en `en` */
int  svgd_letras(struct svg *S, int n, const int64_t v[2], int desde, int cuantas, int64_t r[6]);  /* cuantas letras tiene; r: ancho, principio x y, final x y */
int64_t svgd_medida(struct svg *S, int n, const char *nom, int64_t rel, int64_t def);
int  svgd_dentro(struct svg *S, int n, const int64_t v[2], int64_t x, int64_t y, int trazo);
#endif
