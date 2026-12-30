#ifndef SOMA_WEB_FONT_H
#define SOMA_WEB_FONT_H
#include <stdint.h>
/* Texto proporcional antialiasado (DejaVu Sans incrustada) para el motor web. Anchos en 1/64 px. */
#define WF_BOLD   1
#define WF_ITALIC 2
#define WF_MONO   4
#define WF_RAW    0x40   /* PARCHE 085: sin los ajustes de fuente de la interfaz (contenido web) */
#define WF_WEB    0x80   /* SOMA_182: contenido de paginas web: usa Liberation Sans (anchos de Arial) si g_wf182_on */
#define WF_LIB    0x100  /* SOMA_184: texto con Liberation Sans aunque no sea contenido web (familia de la interfaz = Liberation) */
#define WF_ORB    0x200  /* SOMA_225: SOMA Orbital (fuente propia) */
#define WF_TEC    0x400  /* SOMA_225: SOMA Tecnica (fuente propia) */
#define WF_SERIF  0x800  /* SOMA_347_NAVEGADOR_SERIF: contenido web con font-family serif: Liberation Serif (anchos de Times) */
/* SOMA_517_FUENTES: bits 24..29 = familia anadida (fuentes_lista.h) + 1; lo que no tenga sale de DejaVu */
#define WF_XFAM(i) ((((int)(i) + 1) & 0x3F) << 24)
#define WF_XMASK   (0x3F << 24)
/* SOMA_348_FUENTES_WEB: bits 16..23 = cara de @font-face (WF_FACE(id)); si no tiene el glifo, se usa la de respaldo */
#define WF_FACE(id) (((int)(id) & 0xFF) << 16)
int wf_web_add(uint8_t *sfnt, uint32_t n, uint32_t key, int bold);   /* 0 = no cabe o no es TrueType; si no, la cara (sfnt pasa a ser suyo) */
/* SOMA_995_LETRAS: fuentes variables. bold: bit 0 = ya es negrita (no se engorda), bit 1 = ya es cursiva (no se inclina) */
int wf_web_eje(int face, uint32_t tag, int *mn, int *mx);              /* 1 si la cara tiene ese eje (limites en unidades enteras) */
int wf_web_inst(int face, const uint32_t *tag, const int32_t *val, int n);   /* la cara con los ejes en esos valores (16.16); la misma si no es variable */
void wf_web_une(int a, int b);                                         /* dos trozos (unicode-range) de la misma letra: lo que no tenga uno lo pone el otro */
extern uint32_t wf_falta[512]; extern int wf_nfalta;                   /* signos que no tiene ninguna: cara << 24 | signo */
/* SOMA_996_PARES: rasgos de la letra (font-feature-settings...): un juego numerado (1 a 127), que va en los bits 3 a 5 y 12 a 15 */
#define WF_RAS(k) (((int)(k) & 7) << 3 | ((int)(k) >> 3 & 15) << 12)
int wf_rasgos(const uint32_t *tag, const uint8_t *v, int n);
extern void (*wf_web_marca)(uint8_t *usada); int wf_web_poda(void); uint32_t wf_web_ocupa(void);      /* SOMA_1333: soltar las que no usa ninguna pagina; cuantas suelta */
int wf_web_find(uint32_t key);                                       /* cara ya cargada con esa clave (hash de la URL) o 0 */
extern int g_wf182_on;   /* SOMA_182: definido en web_css.c; lo fija web_page.c segun soma.webfont=off */
int  wf_init(void);                                             /* 1 si hay fuente */
int  wf_width64(const char *s, uint32_t n, int px, int fl);     /* ancho en 1/64 px (UTF-8) */
int  wf_width(const char *s, uint32_t n, int px, int fl);       /* ancho en px (redondeado arriba) */
uint32_t wf_grupo(const char *s, uint32_t n);                            /* SOMA_976_EMOJI: bytes de lo que se ve como un solo signo (un emoji con sus adornos) */
int wf_sig(const char *s, uint32_t n, int px, int fl, uint32_t *bytes);  /* su ancho (1/64 px) y sus bytes */
int  wf_cp_adv64(uint32_t cp, int px, int fl);
/* SOMA_1119: s empieza por una letra que ni se ve ni ocupa (ancho cero, guion opcional, marcas de sentido): tampoco lleva letter-spacing. Cuantos octetos son, o 0 */
static inline uint32_t wf_nulo(const char *s)
{
    const unsigned char *u = (const unsigned char *)s; if (u[0] == 0xC2) return u[1] == 0xAD ? 2 : 0;
    if (u[0] == 0xE2) return (u[1] == 0x80 && ((u[2] >= 0x8B && u[2] <= 0x8F) || (u[2] >= 0xAA && u[2] <= 0xAE))) || (u[1] == 0x81 && u[2] == 0xA0) ? 3 : 0;
    return u[0] == 0xEF && u[1] == 0xBB && u[2] == 0xBF ? 3 : 0;
}
void wf_para_webs(void);
extern int wf_ls;                         /* SOMA_992: letter-spacing de lo que se pinta, en 1/1024 px (0 = nada) */
void wf_draw(int32_t x, int32_t baseline_y, const char *s, uint32_t n, int px, uint32_t rgb, int fl, int alpha);
int  wf_ascent(int px);
int  wf_descent(int px);
int  wf_web_ascent(int px);                                     /* SOMA_182: como wf_ascent, para contenido web */
int  wf_web_descent(int px);
int  wf_chino(const char *s, uint32_t n, int fl);               /* SOMA_1133: hay algo que sale de la letra de respaldo de chino, japones y coreano */
void wf_medidas(int px, int fl, int *a, int *d, int *hueco);     /* SOMA_967: las de la fuente de verdad */
/* PARCHE 085: fuente de la interfaz (Ajustes): familia (0 sans, 1 mono) y escala en %. wf_ui_gen cambia con cada ajuste. */
void wf_ui_set(int mono, int scale);
/* SOMA_184: familia de la interfaz y los documentos: WF_FAM_SANS (DejaVu Sans), WF_FAM_MONO (DejaVu Sans Mono), WF_FAM_LIBERATION */
#define WF_FAM_SANS 0
#define WF_FAM_MONO 1
#define WF_FAM_LIBERATION 2
#define WF_FAM_ORBITAL 3      /* SOMA_225: fuentes propias */
#define WF_FAM_TECNICA 4
#define WF_FAM_X0 16          /* SOMA_517_FUENTES: WF_FAM_X0 + i = familia i de fuentes_lista.h */
void wf_ui_set_family(int fam, int scale);
int  wf_ui_family(void);
int  wf_ui_mono(void);
int  wf_ui_scale(void);
uint32_t wf_ui_gen(void);
int  wf_ui_px(int px);
#endif
