/* SOMA_370_SSH: emulador de terminal VT100/xterm para el cliente SSH (lo que mandan bash, nano, vim, htop, mc, tmux, less...).
 * Pantalla de celdas (caracter, color de letra y de fondo, atributos), cursor, zona de desplazamiento, pantalla alternativa, historial,
 * colores de 16, 256 y 24 bits, juego de lineas DEC, modos de xterm (cursor de aplicacion, pegado entre corchetes, ajuste de linea),
 * respuestas a DA y DSR, y las teclas de SOMA convertidas a lo que espera el otro lado. Puro: se prueba en el anfitrion. */
#ifndef SOMA_VT_CORE_H
#define SOMA_VT_CORE_H
#include <stdint.h>

#define VT_COLS_MAX  300
#define VT_FILAS_MAX 150
#define VT_HIST      1000
#define VT_DEF       0xFFFFFFFFu            /* color por defecto */
enum { VTA_NEGRITA = 1, VTA_SUBRAYA = 2, VTA_INVERSO = 4, VTA_TENUE = 8, VTA_CURSIVA = 16, VTA_TACHADO = 32, VTA_OCULTO = 64 };

struct vt_celda { uint32_t cp, fg, bg; uint8_t at; };
struct vt {
    int cols, filas;
    struct vt_celda *pant, *alt, *hist;     /* hist: VT_HIST filas de VT_COLS_MAX */
    uint16_t *hist_cols;
    int en_alt, hist_n, hist_ini;
    int cx, cy, sx, sy; uint32_t sfg, sbg; uint8_t sat; int sg0, sg1, sgl;   /* cursor y lo guardado con ESC 7 */
    int arriba, abajo;                       /* zona de desplazamiento (filas, incluidas) */
    uint32_t fg, bg; uint8_t at;
    int pend_ajuste, app_cursor, cursor_visible, autoajuste, origen, insertar, corchetes, app_teclado;
    int g0, g1, gl;                          /* 1 = lineas DEC */
    uint8_t tabs[VT_COLS_MAX];
    /* lector */
    int est; int par[16]; int npar; char priv, inter; uint8_t u8[4]; int u8n, u8need; uint32_t ultimo;
    char osc[200]; int oscn;
    char titulo[128];
    char resp[128]; int respn;               /* lo que hay que contestar al otro lado */
    int vista;                               /* filas de historial que se ven (0 = abajo del todo) */
    uint32_t ver;
};

int  vt_init(struct vt *t, int cols, int filas);      /* 0 = bien */
void vt_libera(struct vt *t);
void vt_escribe(struct vt *t, const uint8_t *d, uint32_t n);
void vt_tamano(struct vt *t, int cols, int filas);
void vt_reinicia(struct vt *t);
/* la celda que se ve en (fila, col) contando el historial desplazado (t->vista) */
const struct vt_celda *vt_celda(const struct vt *t, int fila, int col);
/* una tecla de SOMA (codigo de doc_gui/hoja: 16 arriba, 14 abajo, 2 izq, 6 der, 1 inicio, 5 fin, 28 RePag, 29 AvPag, 4 Supr,
 * 8/127 retroceso, 13 Intro, 9 Tab, 27 Esc; con ctrl: el caracter de control). Devuelve bytes en o (0 = nada). */
int  vt_tecla(const struct vt *t, int c, int ctrl, int shift, char *o, int cap);
/* texto de la pantalla visible entre (f0,c0) y (f1,c1) incluidos, para copiar (UTF-8, lineas con \n, sin espacios al final) */
uint32_t vt_texto(const struct vt *t, int f0, int c0, int f1, int c1, char *o, uint32_t cap);
uint32_t vt_paleta(int i);                  /* color xterm 0..255 */
#endif
