#ifndef SOMA_PRES_CORE_H
#define SOMA_PRES_CORE_H
/* SOMA_632_PRES_NUCLEO: Presentaciones, el equivalente de PowerPoint de SOMA. Este es el nucleo puro (sin memoria dinamica ni
 * estado global; se prueba en el anfitrion): el modelo (diapositivas con elementos de texto, imagen y forma), los temas, los
 * disenos de diapositiva con sus huecos, el archivo de texto "SOMA-PRES 1", la maquetacion del texto (lineas, vinetas,
 * autoajuste) y el dibujo de una diapositiva en un bufer ARGB a cualquier tamano.
 *
 * Coordenadas: un lienzo de PR_ALTO unidades de alto (1080) y 1920 (16:9) o 1440 (4:3) de ancho; se escala al dibujar.
 * Colores: 0x00RRGGBB, o PR_C(i) = el color i del tema (asi cambiar de tema cambia todo), o PR_NADA (transparente).
 * El texto y la imagen los pone quien llama (struct pr_lienzo): en el nucleo, las fuentes de SOMA y el decodificador aislado. */
#include <stdint.h>

#define PR_MAX       100          /* diapositivas */
#define PR_ELEM      20           /* elementos por diapositiva */
#define PR_TEXTO     640          /* bytes de texto de un elemento (UTF-8; '\n' separa parrafos; '\t' al principio = nivel) */
#define PR_RUTA      192
#define PR_NOTAS     1024
#define PR_NOMBRE    64
#define PR_ALTO      1080
#define PR_LINEAS    64           /* lineas maquetadas de un elemento */

enum { PR_E_TEXTO = 1, PR_E_IMAGEN = 2, PR_E_FORMA = 3, PR_E_TABLA = 4, PR_E_GRAFICO = 5, PR_E_N };   /* SOMA_639_PRES_PRO: tablas y graficos */
/* SOMA_639_PRES_PRO: tablas y graficos guardan sus datos en el texto: filas separadas por '\n' y celdas por '\t'.
 * Grafico: la primera fila son los nombres de las series (su primera celda no se usa) y cada fila siguiente una categoria con
 * sus valores. En la tabla, "forma" lleva el estilo (PR_TB_*); en el grafico, el tipo (PR_G_*). PR_NUMERADA: ver los valores. */
enum { PR_G_COLUMNAS = 0, PR_G_BARRAS, PR_G_LINEAS, PR_G_TARTA, PR_G_ANILLO, PR_G_N };
#define PR_TB_CABECERA 1u
#define PR_TB_BANDAS   2u
#define PR_TB_COL1     4u
#define PR_TAB_FIL     16          /* filas como mucho (con la cabecera) */
#define PR_TAB_COL     8           /* columnas como mucho */
/* papel: el hueco del diseno que ocupa (vacio, en el editor se ve una pista; al presentar, nada) */
enum { PR_P_LIBRE = 0, PR_P_TITULO, PR_P_SUBTITULO, PR_P_CUERPO, PR_P_CUERPO2, PR_P_IMAGEN, PR_P_N };
enum { PR_F_RECT = 0, PR_F_REDONDO, PR_F_ELIPSE, PR_F_LINEA, PR_F_FLECHA, PR_F_TRIANGULO, PR_F_ESTRELLA, PR_F_N };
enum { PR_A_IZQ = 0, PR_A_CENTRO, PR_A_DER };
enum { PR_V_ARRIBA = 0, PR_V_MEDIO, PR_V_ABAJO };
#define PR_NEGRITA   1u
#define PR_CURSIVA   2u
#define PR_VINETAS   4u
#define PR_NUMERADA  8u
#define PR_SOMBRA    16u          /* sombra suave (formas, imagenes y texto) */
enum { PR_FAM_TEMA = 0, PR_FAM_SANS, PR_FAM_SERIF, PR_FAM_MONO, PR_FAM_N };
/* animaciones de entrada (al presentar, en orden) y transiciones entre diapositivas */
enum { PR_AN_NADA = 0, PR_AN_APARECE, PR_AN_FUNDIDO, PR_AN_SUBE, PR_AN_ZOOM, PR_AN_N };
enum { PR_T_CORTE = 0, PR_T_FUNDIDO, PR_T_EMPUJA, PR_T_BARRIDO, PR_T_ZOOM, PR_T_N };
/* disenos de diapositiva */
enum { PR_D_PORTADA = 0, PR_D_TITULO_TEXTO, PR_D_DOS_COLUMNAS, PR_D_SECCION, PR_D_IMAGEN_TEXTO, PR_D_SOLO_TITULO, PR_D_CITA, PR_D_BLANCO, PR_D_N };
/* colores del tema */
enum { PR_CT_FONDO = 0, PR_CT_FONDO2, PR_CT_TEXTO, PR_CT_TITULO, PR_CT_ACENTO, PR_CT_ACENTO2, PR_CT_ACENTO3, PR_CT_SUAVE, PR_CT_N };
#define PR_C(i)   (0x01000000u | (uint32_t)(i))
#define PR_NADA   0x02000000u
#define PR_TEMAS  8

struct pr_elem {
    uint8_t  tipo, papel, forma, alin, valin, flags, familia, anim;
    uint8_t  anim_orden, opacidad;             /* opacidad 0..100 */
    uint16_t tam;                              /* tamano de la letra en el lienzo (px a 1080 de alto) */
    int16_t  x, y, w, h;                       /* en el lienzo */
    uint32_t color, relleno, borde;            /* letra, relleno, borde */
    uint8_t  grosor;                           /* del borde o de la linea, en el lienzo */
    uint8_t  recorte;                          /* imagen: 0 llenar (recorta), 1 encajar (entera) */
    char     texto[PR_TEXTO];
    char     ruta[PR_RUTA];
};
struct pr_diapo {
    uint8_t  diseno, trans, nelem, oculta;
    uint16_t trans_ms;
    uint32_t fondo;                            /* PR_NADA = el del tema */
    char     notas[PR_NOTAS];
    struct pr_elem e[PR_ELEM];
};
struct pr_pres {
    char     nombre[PR_NOMBRE];
    uint8_t  tema, ancho43;                    /* ancho43: 1 = 4:3 */
    uint16_t n;
    /* SOMA_639_PRES_PRO: el patron (como el de PowerPoint): en todas las diapositivas menos la portada, el logo, el pie y el numero */
    uint8_t  pie_num;
    char     pie[96];
    char     logo[PR_RUTA];
    struct pr_diapo d[PR_MAX];
};
struct pr_tema {
    const char *nombre;
    uint32_t c[PR_CT_N];
    uint8_t  fam_titulo, fam_texto;
    uint8_t  deco;                             /* adorno: 0 nada, 1 barra a la izquierda, 2 franja abajo, 3 circulos, 4 raya bajo el titulo, 5 marco */
};

const struct pr_tema *pr_tema(int i);
const char *pr_nombre_diseno(int d);           /* "portada", "titulo-texto"... (los del archivo y las ordenes) */
const char *pr_titulo_diseno(int d);           /* "Portada", "Título y texto"... (los de la ventana) */
const char *pr_nombre_trans(int t);
const char *pr_nombre_anim(int a);
const char *pr_nombre_forma(int f);
int  pr_ancho(const struct pr_pres *p);        /* 1920 o 1440 */
uint32_t pr_color(const struct pr_pres *p, uint32_t c);   /* resuelve PR_C(i); PR_NADA se queda */

/* ---- operaciones (0 bien, < 0 no se puede) */
void pr_nueva(struct pr_pres *p, const char *nombre, int tema, int ancho43);   /* con una portada */
int  pr_diapo_anade(struct pr_pres *p, int detras, int diseno);  /* detras = -1: al principio; devuelve el indice */
int  pr_diapo_quita(struct pr_pres *p, int i);
int  pr_diapo_mueve(struct pr_pres *p, int de, int a);
int  pr_diapo_duplica(struct pr_pres *p, int i);
int  pr_diapo_diseno(struct pr_pres *p, int i, int diseno);       /* cambia el diseno: los textos pasan a los huecos nuevos por papel */
int  pr_elem_anade(struct pr_pres *p, int d, int tipo);           /* en el centro, con valores del tema; devuelve el indice */
int  pr_elem_quita(struct pr_pres *p, int d, int e);
int  pr_elem_orden(struct pr_pres *p, int d, int e, int al_frente); /* traer al frente (1) o enviar al fondo (0); devuelve el nuevo indice */
int  pr_texto(struct pr_pres *p, int d, int e, const char *t);
int  pr_hueco(const struct pr_diapo *dp, int papel);              /* elemento con ese papel o -1 */
int  pr_pon_tema(struct pr_pres *p, int t);
int  pr_pon_formato(struct pr_pres *p, int ancho43);              /* reescala x y w */
/* SOMA_639_PRES_PRO */
const char *pr_nombre_grafico(int g);          /* "columnas", "barras"... */
const char *pr_titulo_grafico(int g);          /* "Columnas", "Barras"... */
int  pr_celdas(const char *t, int *filas, int *cols);                         /* tamano de la tabla (como mucho PR_TAB_FIL x PR_TAB_COL) */
int  pr_celda(const char *t, int f, int c, char *out, uint32_t cap);           /* 0 bien (vacia si no hay) */
int  pr_pon_celda(char *t, uint32_t cap, int f, int c, const char *v);         /* 0 bien, -1 no cabe (sin cambios) */
enum { PR_TC_FILA_MAS = 0, PR_TC_FILA_MENOS, PR_TC_COL_MAS, PR_TC_COL_MENOS };
int  pr_tabla_cambia(char *t, uint32_t cap, int op, int donde);                /* anade (detras de donde) o quita filas o columnas */
int  pr_num(const char *s, int64_t *v);                                        /* "1.234,5" -> 123450 (centesimas); 1 si es un numero */
void pr_num_txt(int64_t v, char *o, uint32_t cap);                             /* 123450 -> "1.234,5" */
enum { PR_AL_IZQ = 0, PR_AL_CENTRO, PR_AL_DER, PR_AL_ARRIBA, PR_AL_MEDIO, PR_AL_ABAJO };
int  pr_elem_alinea(struct pr_pres *p, int d, int e, int como);                /* en la diapositiva */

/* ---- archivo "SOMA-PRES 1" (texto). pr_guarda: bytes escritos o -1 si no cabe; pr_lee: 0 bien, -1 no es valido */
int  pr_guarda(const struct pr_pres *p, char *out, uint32_t cap);
int  pr_lee(struct pr_pres *p, const char *txt, uint32_t n);

/* ---- maquetar texto. ancho(s, n, px, fl) = ancho en px de s[0..n) (fl = PR_NEGRITA|PR_CURSIVA y familia << 8) */
typedef int (*pr_ancho_fn)(void *u, const char *s, uint32_t n, int px, int fl);
struct pr_linea { uint16_t ini, len; uint8_t nivel, primera; uint16_t num; };
/* parte el texto en lineas de como mucho w px (con el sangrado de las vinetas). Devuelve el numero de lineas (<= max) */
int  pr_maqueta(const char *t, int w, int px, int fl, int vinetas, pr_ancho_fn f, void *u, struct pr_linea *L, int max);
int  pr_alto_texto(int nlineas, const struct pr_linea *L, int px, int vinetas);   /* alto total (con el espacio entre parrafos) */
/* el tamano (px) con el que el texto cabe en w x h, desde px hacia abajo hasta la mitad (autoajuste, como PowerPoint) */
int  pr_autoajuste(const char *t, int w, int h, int px, int fl, int vinetas, pr_ancho_fn f, void *u);

/* ---- dibujar */
struct pr_lienzo {
    void *u;
    pr_ancho_fn ancho;
    /* texto en buf (W x H) con la linea base en y; alpha 0..255 */
    void (*texto)(void *u, uint32_t *buf, int W, int H, int x, int y, const char *s, uint32_t n, int px, uint32_t rgb, int fl, int alpha);
    int  (*asc)(void *u, int px);                                   /* lo que sube la letra sobre la base */
    /* los pixeles de una imagen (cualquier tamano; *w, *h) o 0 si no se puede */
    const uint32_t *(*imagen)(void *u, const char *ruta, uint32_t *w, uint32_t *h);
};
#define PR_MODO_EDITAR 1u           /* ensena las pistas de los huecos vacios */
/* anim: estado de las animaciones de entrada: los elementos con anim_orden > paso no se ven; el del paso "paso" va a "fase" (0..1000) */
struct pr_anim { int paso; int fase; };
void pr_pinta(const struct pr_pres *p, int d, uint32_t *buf, int W, int H, const struct pr_lienzo *L, uint32_t modo, const struct pr_anim *an);
/* SOMA_633_PRES_VENTANA: la maquetacion de un elemento de texto tal como se dibuja (para escribir en el sitio: cursor y clic) */
struct pr_maq {
    const char *t; int vacio, px, nl, lh, gap, x, y, w, h, vin, fl;
    int lx[PR_LINEAS], ly[PR_LINEAS];          /* donde empieza el texto de cada linea y su parte de arriba (px del bufer) */
    struct pr_linea L[PR_LINEAS];
};
/* W = ancho del bufer donde se dibuja la diapositiva (da la escala) */
void pr_maquetar_elem(const struct pr_pres *p, const struct pr_elem *e, int W, const struct pr_lienzo *L, struct pr_maq *m);
void pr_cursor_xy(const struct pr_maq *m, const struct pr_lienzo *L, uint32_t off, int *x, int *y, int *h);   /* off en bytes del texto */
uint32_t pr_cursor_en(const struct pr_maq *m, const struct pr_lienzo *L, int x, int y);                     /* el byte mas cercano a (x, y) */
int  pr_linea_de(const struct pr_maq *m, uint32_t off);                                                     /* linea del cursor */
/* piezas sueltas del dibujo (las usa tambien la ventana) */
void pr_rellena_forma(uint32_t *buf, int W, int H, int forma, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t argb);   /* coords en 1/16 px */
void pr_raya(uint32_t *buf, int W, int H, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t grosor, uint32_t argb);    /* 1/16 px */
int  pr_pasos(const struct pr_diapo *dp);      /* cuantos pasos de animacion tiene (el mayor anim_orden) */
#endif
