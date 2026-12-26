/* SOMA_1136_WEBGL: el dibujo de WebGL 1 y 2 por programa, sin tarjeta grafica. gl.c: estado, texturas y destinos; ras.c: vertices, triangulos y
 * pixeles; sl.c: el lenguaje de sombreado; gljs.c: lo que ve JavaScript. */
#ifndef SOMA_GL_H
#define SOMA_GL_H
#include "sl.h"
#define GL_ATR 16                       /* atributos */
#define GL_UNI 32                       /* unidades de textura */
#define GL_COL 8                        /* colores a la vez */
#define GL_UBO 24
#define GL_TFB 4
#define GL_LADO 4096                    /* lado mayor de una textura */
#define GL_NIV 13
enum { SF_NO, SF_RGBA8, SF_F32, SF_I32, SF_PROF };       /* como se guarda: 4 bytes, 4 float, 4 enteros, o profundidad en float con la plantilla aparte */
/* un plano de pixeles (nivel de una textura, renderbuffer o la pantalla); fila 0 abajo. ms muestras, una detras de otra */
struct glimg { int w, h, d, ms; uint8_t sf, srgb, can, uns, hayp, hays; uint32_t ifmt; void *px; uint8_t *st; uint32_t bytes; };   /* can: canales que existen (1 r, 2 g, 4 b, 8 a) */
enum { GO_BUF = 1, GO_TEX, GO_PROG, GO_SH, GO_FB, GO_RB, GO_VAO, GO_SAM, GO_QRY, GO_SYNC, GO_TF, GO_LOC };
struct glo { struct glo *sig; uint8_t tipo, borrado, hecho; int uso, ix; uint32_t tarea; struct gl *g; };       /* uso: cuantos sitios lo tienen puesto; ix: su objeto de JavaScript */
struct glbuf { struct glo o; uint8_t *d; uint32_t n; uint32_t uso, dest; uint32_t rev; };
struct glsam { struct glo o; int minf, magf, ws, wt, wr, cmpm, cmpf; float minl, maxl, anis; };
struct gltex { struct glo o; uint32_t dest; struct glimg im[6][GL_NIV]; struct glsam s; int base, maxn, inmut, niveles; };
struct glrb { struct glo o; struct glimg im; int ms; };
struct glat { struct gltex *t; struct glrb *r; int cara, nivel, capa; };
struct glfb { struct glo o; struct glat col[GL_COL], prof, plan, ds; uint32_t draw[GL_COL], read; };
struct glat_v { struct glbuf *b; int on, n, norm, paso, div, ent; uint32_t tipo, off; };
struct glvao { struct glo o; struct glat_v a[GL_ATR]; struct glbuf *ind; };
struct glsh { struct glo o; uint32_t tipo; char *src; uint32_t nsrc; struct sl_prog *p; };
struct gluni { char nom[SL_NOM * 2]; struct sl_ty t; int slot[2], tam, bloque, off, paso, mpaso, fila, act; };      /* un uniforme activo (o miembro de un bloque): su sitio en cada sombreador */
struct glatr { char nom[SL_NOM]; struct sl_ty t; int loc, slot, tam; };
struct gllig { uint16_t reg; uint8_t loc, c, b; };
struct glej { uint32_t *r; uint32_t nreg; };
struct glprog { struct glo o; struct glsh *sh[2]; struct sl_prog *p[2]; int ligado, valido; char log[1024]; struct gluni *u; int nu; struct glatr *a; int na; uint32_t *uv[2]; uint32_t rev; int *vmap; int nvar; uint8_t *vplano;
    struct { char nom[SL_NOM]; int loc; } *pide; int npide; struct { char nom[64]; int tam, bind, m0, nm, ref[2]; } *bl; int nbl; struct gllig *le; uint32_t nle; uint32_t brev[GL_UBO]; struct glbuf *bbuf[GL_UBO];
    struct { char nom[SL_NOM]; int slot, tam; struct sl_ty t; } *tfv; int ntfv, tfsep; int nsh[2]; };
struct glloc { struct glo o; struct glprog *p; int u, el; uint32_t rev; };
struct glqry { struct glo o; uint32_t dest, val; int act; };
struct gltf { struct glo o; int act, pausa; uint32_t modo; struct { struct glbuf *b; uint32_t off, n; } b[GL_TFB]; uint32_t esc; };
struct glcara { uint32_t fun; int ref; uint32_t mk, wmk, f, zf, zp; };       /* plantilla por cada cara */
struct gl {
    struct gl *sig; void *rt, *lienzo; int v2, w, h, alfa, prof, plan, aa, premul, conserva, perdido, sucio, presentado, limpio; uint32_t err; uint32_t ext; void *jo;
    struct glo *objs, *muertos; struct glimg bc, bp;                                  /* la pantalla: color y profundidad */
    /* estado */
    struct glvao vao0, *vao; struct glbuf *bar, *bcr, *bcw, *bpp, *bpu, *bun, *btf; struct { struct glbuf *b; uint32_t off, n; } ubo[GL_UBO];
    float atr[GL_ATR][4]; uint8_t atr_b[GL_ATR]; struct gltex *tex[GL_UNI][4]; struct glsam *sam[GL_UNI]; int uni; struct glprog *prog; struct glfb *fbd, *fbr; struct glrb *rb; struct gltf tf0, *tf; struct glqry *qry[3];
    int vp[4], sc[4]; float dn, df, cc[4], cd; int cs; uint8_t cm[GL_COL][4]; int zw; uint32_t zf; struct glcara pl[2]; uint8_t mez[GL_COL]; uint32_t bs[GL_COL][2], bd[GL_COL][2], be[GL_COL][2]; float bc4[4];
    uint32_t cull, front; float lw, po[2], cov; int covi; uint8_t c_cull, c_prof, c_plan, c_sc, c_po, c_dit, c_a2c, c_cov, c_rd; uint32_t draw0, read0; uint32_t hint, hder;
    int upa, ppa, url, usr, usp, uih, usi, prl, psr, psp, flip, uprem, ucs;
    uint32_t bytes; struct glej ej[8]; /* 0..3 vertices, 4..7 puntos: uno por nucleo */ uint32_t draws, tarea, cuadro, borrados; uint64_t t0; float *vb; uint32_t nvb;
};
/* gl.c */
struct gl *gl_nuevo(int w, int h, int v2, int alfa, int prof, int plan, int aa);
void gl_libera(struct gl *g); void gl_reinicia(struct gl *g); int gl_tamano(struct gl *g, int w, int h); void gl_presenta(struct gl *g, uint32_t *px, int w, int h);
void gl_error(struct gl *g, uint32_t e);
int img_pon(struct gl *g, struct glimg *m, int w, int h, int d, int ms, uint32_t ifmt); void img_quita(struct gl *g, struct glimg *m);
int fmt_info(uint32_t ifmt, int *sf, int *can, int *srgb, int *uns);        /* 0: no existe */
int gl_sube(struct gl *g, struct glimg *m, int x, int y, int z, int w, int h, int d, uint32_t fmt, uint32_t tipo, const uint8_t *px, uint32_t n);   /* desde memoria, con las normas de UNPACK */
void gl_sube_argb(struct gl *g, struct glimg *m, int x, int y, int z, const uint32_t *px, int pw, int sx, int sy, int w, int h, uint32_t fmt, uint32_t tipo);   /* desde una imagen, un canvas o un video */
int fmt_bytes(uint32_t fmt, uint32_t tipo);
struct glimg *at_img(struct glat *a); uint32_t fb_estado(struct gl *g, struct glfb *f); struct glimg *fb_col(struct gl *g, struct glfb *f, int i); struct glimg *fb_prof(struct gl *g, struct glfb *f, int plantilla);
void gl_borra(struct gl *g, uint32_t bits, int i, const float *f, const int32_t *e, float z, int s); int gl_hay_lectura(struct gl *g); int gl_lee_float(struct gl *g); int gl_lee(struct gl *g, int x, int y, int w, int h, uint32_t fmt, uint32_t tipo, uint8_t *o, uint32_t n); void gl_copia_tex(struct gl *g, struct glimg *m, int dx, int dy, int dz, int x, int y, int w, int h); void gl_blit(struct gl *g, const int *s, const int *d, uint32_t bits, int lin); void gl_mipmap(struct gl *g, struct gltex *t);
void gl_enlaza(struct gl *g, struct glprog *p); void prog_vacia(struct glprog *p); int tex_completa(const struct gl *g, const struct gltex *t, const struct glsam *s); void resuelve(const struct glimg *m, int z, int x, int y, float o[4]);
/* ras.c */
void gl_dibuja(struct gl *g, uint32_t modo, int pri, int n, uint32_t itipo, uint32_t ioff, int inst, int indexado);
extern const float ms_pos[4][2];
float gl_hf(uint32_t h); uint32_t gl_fh(float f); extern float srgb_lin[256]; uint32_t lin_srgb(float v); void gl_tablas(void);
static inline size_t img_ix(const struct glimg *m, int x, int y, int z) { return ((size_t)z * (size_t)m->h + (size_t)y) * (size_t)m->w + (size_t)x; }

#define E_ENUM 0x0500
#define E_VALOR 0x0501
#define E_OPER 0x0502
#define E_MEM 0x0505
#define E_FB 0x0506
#endif
