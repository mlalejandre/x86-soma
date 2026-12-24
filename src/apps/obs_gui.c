/* SOMA_1065_OBS_APP: la ventana del Observatorio. Arriba, las seis vistas y el boton de escuchar. En el radar, el equipo esta en el
 * centro y cada emisor a su distancia; el elegido ensena su margen de error como una zona. A la derecha, el resumen del lugar o la
 * ficha del elegido. Todo se pulsa por una lista de zonas (g_z) que rehace cada pintado. */
#include "obs_gui.h"
#include "obs_srv.h"
#include "obs_radar.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "idt.h"
#include "hora.h"
#include "textfield.h"
#include "wpa.h"
#include "mem.h"
#ifdef __x86_64__
#include "bt.h"
#endif

#define C_WIN   0x00070B14
#define C_CARD  0x000E1626
#define C_CARD2 0x00152036
#define C_LINE  0x001F2C45
#define C_TXT   0x00E8EEF8
#define C_DIM   0x0091A0BA
#define C_FAINT 0x005D6C88
#define C_WIFI  0x0038BDF8
#define C_BT    0x00A78BFA
#define C_CON   0x0034D399
#define C_AMBAR 0x00FBBF24
#define C_ROJO  0x00F87171
#define FF(c)   (0xFF000000u | (c))
#define AL(a, c) (((uint32_t)(a) << 24) | (c))

int keyboard_last_mods(void);
int keyboard_ctrl_held(void);
int keyboard_shift_held(void);
extern int hz_mov_on;

enum { V_RADAR = 0, V_LISTA, V_CANALES, V_DIARIO, V_ESCENAS, V_OPC, V_N };
enum { Z_VISTA = 1, Z_ON, Z_EMISOR, Z_FILTRO, Z_ZOOM, Z_NOMBRE, Z_NOMBRE_OK, Z_NOMBRE_NO, Z_CAMPO, Z_CALIBRA, Z_CAL_MM, Z_CERRAR, Z_BT, Z_GIRO, Z_GIRO_SIG, Z_GIRO_NO, Z_DI_CON, Z_DI_BORRA, Z_DI_BORRA_SI,
       Z_ESC, Z_ESC_NUEVA, Z_ESC_BORRA, Z_OPCION, Z_ENTORNO, Z_FONDO_MAPA,
       Z_REC, Z_REC_MOV, Z_REC_MIDE, Z_REC_FIN, Z_REC_NO,
       Z_PREGUNTA, Z_LUGAR, Z_ESC_PLANO,
       Z_CALC, Z_ANCLA, Z_SITIO, Z_SITIO_BORRA, Z_GEO, Z_GUIA_SIG, Z_GUIA_NO,
       Z_VISTA3D, Z_PISO, Z_PISOS, Z_CASA, Z_HABV, Z_MEDIR, Z_FOCO };                                             /* SOMA_1070_OBS_ESFERA */   /* SOMA_1069_OBS_POSICION */                      /* SOMA_1067_OBS_PREGUNTA, SOMA_1067_OBS_LUGARES */   /* SOMA_1066_OBS_RECORRIDO */
struct zona { int16_t x, y, w, h; uint8_t a; int16_t id; };
#define NZ 360
static struct zona *g_z; static int g_nz;                         /* en g_t (SOMA_1068_OBS_METADATOS: las tablas grandes, del monton y no de la imagen) */
static int g_ini, g_vista, g_sel = -1, g_hov, g_hov_id, g_edit, g_cal, g_zoom, g_filtro = 7, g_lscroll, g_dscroll, g_dcon, g_dborra, g_esc = -1, g_total_d;
static uint32_t g_gver = 1, g_visto; static uint64_t g_t_anim;
static char g_buf[OBS_ETIQUETA]; static struct tfield g_tf;     /* g_edit: 1 nombre de un emisor, 2 nombre de una escena */
static char g_msg[120]; static uint32_t g_msg_col; static uint64_t g_msg_t;
static struct obs_radar g_r;
static uint32_t g_q_visto;                                      /* SOMA_1067_OBS_PREGUNTA: la ultima respuesta ya avisada */
static int g_calc, g_calc_e, g_guia = -1, g_geo_conf;             /* SOMA_1069_OBS_POSICION: los calculos a la vista (de la posicion, de un emisor); el paso del recorrido guiado (-1 = a mano); se esta pidiendo permiso para preguntar por el mapa */
static int32_t g_plan_x, g_plan_y;                              /* SOMA_1066_OBS_RECORRIDO: donde dice la persona que esta ahora (mm) */
#define NF OBS_MAX_EMISORES
static struct obs_fila *g_f; static int g_nf;                    /* lo ultimo pedido al servicio */
static struct obs_resumen g_s;
static struct pos { int32_t r16, a16; uint8_t ok; } *g_pos;       /* donde se ve cada emisor (se acerca poco a poco a su sitio) */

/* ---------------------------------------------------------------- texto y formas */
static int s_len(const char *s) { int n = 0; while (s && s[n]) n++; return n; }
static void s_cat(char *d, const char *s, int max) { int i = s_len(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; if (i < max) d[i] = 0; }
static void s_cpy(char *d, const char *s, int max) { d[0] = 0; s_cat(d, s, max); }
static void s_num(char *d, int64_t v, int max) { char b[24]; int k = 0; if (v < 0) { s_cat(d, "-", max); v = -v; } do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 22); while (k) { char c[2] = { b[--k], 0 }; s_cat(d, c, max); } }
static void s_dos(char *d, int v, int max) { if (v < 10) s_cat(d, "0", max); s_num(d, v, max); }
static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int tw(const char *s, int px, int b) { return has_wf() ? wf_width(s, (uint32_t)s_len(s), px, b ? WF_BOLD : 0) : s_len(s) * 8; }
static void tx(int x, int top, int h, const char *s, int px, uint32_t col, int b)
{
    int n = s_len(s); if (n <= 0) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, b ? WF_BOLD : 0, 255); return; }
    font_draw_string((uint32_t)x, (uint32_t)(top + (h - 10) / 2), s, col, 1);
}
static void txc(int x, int w, int top, int h, const char *s, int px, uint32_t col, int b) { tx(x + (w - tw(s, px, b)) / 2, top, h, s, px, col, b); }
static void txd(int x, int top, int h, const char *s, int px, uint32_t col, int b) { tx(x - tw(s, px, b), top, h, s, px, col, b); }
static int corta(const char *s, char *b, int cap, int px, int bo, int w)      /* recortado con puntos suspensivos; su ancho */
{
    int a = tw(s, px, bo); if (a <= w && s_len(s) < cap) { s_cpy(b, s, cap); return a; }
    int n = s_len(s); if (n > cap - 4) n = cap - 4;
    while (n > 0) { while (n > 0 && ((uint8_t)s[n] & 0xC0) == 0x80) n--; for (int i = 0; i < n; i++) b[i] = s[i]; b[n] = 0; s_cat(b, "\342\200\246", cap); if ((a = tw(b, px, bo)) <= w) return a; n--; }
    b[0] = 0; return 0;
}
static void txr(int x, int top, int h, const char *s, int px, uint32_t col, int b, int w) { char t[128]; corta(s, t, sizeof t, px, b, w); tx(x, top, h, t, px, col, b); }
/* un parrafo en varias lineas; devuelve su alto */
static int parrafo(int x, int y, int w, const char *s, int px, uint32_t col, int lh)
{
    int y0 = y; char l[200]; l[0] = 0;
    while (*s) {
        char p[64]; int k = 0; while (*s == ' ') s++;
        while (s[k] && s[k] != ' ' && k < 62) { p[k] = s[k]; k++; }
        p[k] = 0; s += k; if (!k) break;
        char t[200]; s_cpy(t, l, sizeof t); if (l[0]) s_cat(t, " ", sizeof t); s_cat(t, p, sizeof t);
        if (l[0] && tw(t, px, 0) > w) { tx(x, y, lh, l, px, col, 0); y += lh; s_cpy(l, p, sizeof l); } else s_cpy(l, t, sizeof l);
    }
    if (l[0]) { tx(x, y, lh, l, px, col, 0); y += lh; }
    return y - y0;
}
static void lin(int x0, int y0, int x1, int y1, int g16, uint32_t c) { fb_line_aa(x0, y0, x1, y1, g16, c); }      /* en 1/16 de pixel */
static void L(int x0, int y0, int x1, int y1, int g16, uint32_t c) { fb_line_aa(x0 * 16, y0 * 16, x1 * 16, y1 * 16, g16, c); }
static void disco(int cx, int cy, int r, uint32_t c) { if (r > 0) fb_fill_rrect_aa(cx - r, cy - r, 2 * r, 2 * r, r, c); }
static void caja(int x, int y, int w, int h, int r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, c); }
static void borde(int x, int y, int w, int h, int r, uint32_t c) { fb_stroke_rrect_aa(x, y, w, h, r, c); }
/* un arco: centro y radio en 1/16 de pixel; grados desde arriba, como las agujas */
static void arco(int cx, int cy, int r, int a0, int a1, int g16, uint32_t c)
{
    int pa = r > 40 * 16 ? 6 : r > 12 * 16 ? 12 : 24, px = cx + r * obs_seno(a0) / 1000, py = cy - r * obs_seno(a0 + 90) / 1000;
    for (int a = a0; a < a1;) { a += pa; if (a > a1) a = a1; int x = cx + r * obs_seno(a) / 1000, y = cy - r * obs_seno(a + 90) / 1000; lin(px, py, x, y, g16, c); px = x; py = y; }
}
static void zona(int x, int y, int w, int h, int a, int id) { if (g_z && g_nz < NZ && w > 0 && h > 0) { struct zona *z = &g_z[g_nz++]; z->x = (int16_t)x; z->y = (int16_t)y; z->w = (int16_t)w; z->h = (int16_t)h; z->a = (uint8_t)a; z->id = (int16_t)id; } }
static int encima(int a, int id) { return g_hov == a && g_hov_id == id; }

/* ---------------------------------------------------------------- iconos: s = medio lado, trazo proporcional */
static void icono(int c, int cx, int cy, int s, uint32_t rgb)
{
    uint32_t k = FF(rgb); int g = s * 16 * 2 / 11; if (g < 20) g = 20;
    #define P(ax, ay, bx, by) lin(cx * 16 + (ax) * s * 16 / 100, cy * 16 + (ay) * s * 16 / 100, cx * 16 + (bx) * s * 16 / 100, cy * 16 + (by) * s * 16 / 100, g, k)
    #define A(ax, ay, r, a0, a1) arco(cx * 16 + (ax) * s * 16 / 100, cy * 16 + (ay) * s * 16 / 100, (r) * s * 16 / 100, a0, a1, g, k)
    #define D(ax, ay, r) disco(cx + (ax) * s / 100, cy + (ay) * s / 100, (r) * s / 100 > 0 ? (r) * s / 100 : 1, k)
    switch (c) {
    case OC_ROUTER: A(0, 55, 45, -45, 45); A(0, 55, 88, -45, 45); A(0, 55, 130, -45, 45); D(0, 52, 15); break;
    case OC_MOVIL: P(-45, -90, 45, -90); P(45, -90, 45, 90); P(45, 90, -45, 90); P(-45, 90, -45, -90); P(-12, 66, 12, 66); break;
    case OC_PC: P(-72, -62, 72, -62); P(72, -62, 72, 35); P(72, 35, -72, 35); P(-72, 35, -72, -62); P(-95, 62, 95, 62); break;
    case OC_RELOJ: A(0, 0, 58, 0, 360); P(0, -25, 0, 2); P(0, 2, 20, 14); P(-28, -90, 28, -90); P(-28, 90, 28, 90); P(-28, -90, -34, -50); P(28, -90, 34, -50); P(-28, 90, -34, 50); P(28, 90, 34, 50); break;
    case OC_CASCOS: A(0, 10, 78, -90, 90); P(-78, 10, -78, 60); P(78, 10, 78, 60); P(-78, 60, -50, 60); P(-50, 60, -50, 18); P(-50, 18, -78, 18); P(78, 60, 50, 60); P(50, 60, 50, 18); P(50, 18, 78, 18); break;
    case OC_ALTAVOZ: P(-52, -88, 52, -88); P(52, -88, 52, 88); P(52, 88, -52, 88); P(-52, 88, -52, -88); A(0, 28, 32, 0, 360); D(0, -48, 13); break;
    case OC_TECLADO: P(-95, -50, 95, -50); P(95, -50, 95, 50); P(95, 50, -95, 50); P(-95, 50, -95, -50); for (int q = -60; q <= 60; q += 40) D(q, -14, 8); P(-42, 20, 42, 20); break;
    case OC_RATON: A(0, -30, 50, -90, 90); P(-50, -30, -50, 35); P(50, -30, 50, 35); A(0, 35, 50, 90, 270); P(0, -55, 0, -28); break;
    case OC_TV: P(-90, -65, 90, -65); P(90, -65, 90, 45); P(90, 45, -90, 45); P(-90, 45, -90, -65); P(-40, 75, 40, 75); break;
    case OC_BALIZA: D(0, 0, 22); A(0, 0, 55, 45, 135); A(0, 0, 55, 225, 315); A(0, 0, 90, 45, 135); A(0, 0, 90, 225, 315); break;
    case OC_LLAVES: A(-38, -30, 40, 0, 360); P(-8, -2, 78, 72); P(48, 46, 70, 24); P(66, 62, 86, 42); break;
    case OC_CASA: P(-85, -5, 0, -80); P(0, -80, 85, -5); P(-60, -22, -60, 75); P(-60, 75, 60, 75); P(60, 75, 60, -22); D(0, 26, 17); break;
    case OC_IMPRESORA: P(-50, -35, -50, -85); P(-50, -85, 50, -85); P(50, -85, 50, -35); P(-88, -35, 88, -35); P(88, -35, 88, 40); P(-88, -35, -88, 40); P(-88, 40, -50, 40); P(50, 40, 88, 40); P(-50, 15, 50, 15); P(50, 15, 50, 85); P(50, 85, -50, 85); P(-50, 85, -50, 15); break;
    case OC_COCHE: P(-90, 30, -90, -5); P(-90, -5, -60, -12); P(-60, -12, -38, -55); P(-38, -55, 35, -55); P(35, -55, 60, -12); P(60, -12, 90, -2); P(90, -2, 90, 30); P(-90, 30, 90, 30); D(-48, 34, 20); D(48, 34, 20); break;
    default: P(-38, -45, 38, 45); P(38, 45, 0, 85); P(0, 85, 0, -85); P(0, -85, 38, -45); P(38, -45, -38, 45); break;   /* Bluetooth */
    }
}
enum { I_RADAR = 0, I_LISTA, I_CANALES, I_DIARIO, I_ESCENAS, I_OPC, I_PAUSA, I_VAMOS, I_GIRO, I_LAPIZ, I_REGLA, I_OJO, I_BASURA, I_MAS, I_X, I_ENTRA, I_SALE, I_CERCA, I_LEJOS, I_BIEN, I_IZQ, I_DER, I_RUTA, I_PREG };
static void simbolo(int c, int cx, int cy, int s, uint32_t rgb)
{
    uint32_t k = FF(rgb); int g = s * 16 * 2 / 9; if (g < 22) g = 22;
    switch (c) {
    case I_RADAR: A(0, 0, 90, 0, 360); A(0, 0, 45, 0, 360); P(0, 0, 60, -62); D(-32, 30, 14); break;
    case I_LISTA: for (int q = -60; q <= 60; q += 60) { D(-75, q, 13); P(-38, q, 90, q); } break;
    case I_CANALES: P(-85, 80, -85, 20); P(-42, 80, -42, -30); P(0, 80, 0, -80); P(42, 80, 42, -5); P(85, 80, 85, 45); break;
    case I_DIARIO: A(0, 0, 88, 0, 360); P(0, -50, 0, 5); P(0, 5, 38, 25); break;
    case I_ESCENAS: P(-88, -45, 88, -45); P(88, -45, 88, 75); P(88, 75, -88, 75); P(-88, 75, -88, -45); A(0, 14, 34, 0, 360); P(-35, -45, -20, -75); P(-20, -75, 20, -75); P(20, -75, 35, -45); break;
    case I_OPC: P(-88, -50, 88, -50); P(-88, 0, 88, 0); P(-88, 50, 88, 50); D(-30, -50, 24); D(35, 0, 24); D(-10, 50, 24); break;
    case I_PAUSA: P(-32, -60, -32, 60); P(32, -60, 32, 60); break;
    case I_VAMOS: P(-40, -65, 60, 0); P(60, 0, -40, 65); P(-40, 65, -40, -65); break;
    case I_GIRO: A(0, 0, 80, 40, 330); P(-40, -69, -78, -88); P(-40, -69, -52, -22); P(0, 30, 0, -34); P(0, -34, -20, -12); P(0, -34, 20, -12); break;
    case I_LAPIZ: P(-80, 80, -66, 28); P(-66, 28, 40, -78); P(40, -78, 78, -40); P(78, -40, -28, 66); P(-28, 66, -80, 80); break;
    case I_REGLA: P(-92, -30, 92, -30); P(92, -30, 92, 32); P(92, 32, -92, 32); P(-92, 32, -92, -30); P(-46, -30, -46, 0); P(0, -30, 0, 10); P(46, -30, 46, 0); break;
    case I_BASURA: P(-75, -55, 75, -55); P(-28, -55, -28, -85); P(-28, -85, 28, -85); P(28, -85, 28, -55); P(-55, -55, -45, 85); P(-45, 85, 45, 85); P(45, 85, 55, -55); break;
    case I_MAS: P(-70, 0, 70, 0); P(0, -70, 0, 70); break;
    case I_X: P(-55, -55, 55, 55); P(55, -55, -55, 55); break;
    case I_ENTRA: P(85, 0, -40, 0); P(-40, 0, 5, -45); P(-40, 0, 5, 45); P(-85, -70, -85, 70); break;
    case I_SALE: P(-50, 0, 80, 0); P(80, 0, 35, -45); P(80, 0, 35, 45); P(-85, -70, -85, 70); break;
    case I_CERCA: P(0, -80, 0, 60); P(0, 60, -48, 12); P(0, 60, 48, 12); break;
    case I_LEJOS: P(0, 80, 0, -60); P(0, -60, -48, -12); P(0, -60, 48, -12); break;
    case I_BIEN: P(-70, 5, -20, 55); P(-20, 55, 75, -50); break;
    case I_IZQ: P(80, 0, -60, 0); P(-60, 0, -12, -48); P(-60, 0, -12, 48); break;
    case I_DER: P(-80, 0, 60, 0); P(60, 0, 12, -48); P(60, 0, 12, 48); break;
    case I_PREG: A(0, -30, 42, -90, 130); P(27, 2, 0, 25); P(0, 25, 0, 40); D(0, 72, 11); break;
    case I_RUTA: D(-62, 55, 20); D(0, -10, 20); D(62, -62, 20); P(-62, 55, 0, -10); P(0, -10, 62, -62); break;
    default: A(0, 0, 60, 0, 360); break;
    }
    #undef P
    #undef A
    #undef D
}
static uint32_t color_de(const struct obs_fila *f) { return f->tipo == OBS_T_WIFI ? C_WIFI : C_BT; }
static int icono_de(const struct obs_fila *f) { return f->clase; }

/* 1 principal, 0 normal, 2 peligro, -1 apagado. sim < 0: sin dibujo */
static void boton(int x, int y, int w, int h, int sim, const char *s, int e, int a, int id)
{
    int en = e >= 0 && encima(a, id);
    uint32_t bg = e == 1 ? (en ? 0x000EA5E9 : 0x000284C7) : e == 2 ? (en ? 0x00B91C1C : 0x00991B1B) : e < 0 ? C_CARD : en ? 0x00243352 : 0x001A2741;
    caja(x, y, w, h, h / 2 < 11 ? h / 2 : 11, FF(bg));
    if (!e) borde(x, y, w, h, 11, FF(en ? 0x003B5179 : 0x002B3C5E));
    uint32_t c = e < 0 ? C_FAINT : 0x00FFFFFF; int t = tw(s, 12, 1), i = sim >= 0 ? 14 + (t ? 9 : 0) : 0, x0 = x + (w - t - i) / 2;
    if (sim >= 0) simbolo(sim, x0 + 7, y + h / 2, 7, c);
    tx(x0 + i, y, h, s, 12, c, 1);
    if (e >= 0) zona(x, y, w, h, a, id);
}
static int ficha_chip(int x, int y, const char *s, int on, uint32_t col, int a, int id)
{
    int w = tw(s, 11, on) + 26, en = encima(a, id);
    caja(x, y, w, 26, 13, on ? AL(0x38, col) : FF(en ? 0x001D2A45 : 0x00131D31)); borde(x, y, w, 26, 13, on ? AL(0xB0, col) : FF(0x00263654));
    txc(x, w, y, 26, s, 11, on ? C_TXT : C_DIM, on);
    zona(x, y, w, 26, a, id);
    return w;
}
static void interruptor(int x, int y, int on, int a, int id)
{
    caja(x, y, 44, 24, 12, FF(on ? 0x000EA5E9 : 0x00283650)); disco(on ? x + 32 : x + 12, y + 12, 9, FF(on ? 0x00FFFFFF : 0x0096A5BF)); zona(x - 6, y - 6, 56, 36, a, id);
}
static void barras(int x, int y, int db, uint32_t col)            /* la intensidad en cuatro barras */
{
    int n = db > -55 ? 4 : db > -67 ? 3 : db > -79 ? 2 : 1;
    for (int k = 0; k < 4; k++) { int h = 4 + k * 3; caja(x + k * 5, y + 13 - h, 3, h, 1, k < n ? FF(col) : FF(0x002A3956)); }
}
static void s_dist(char *d, uint32_t mm, int max)
{
    if (mm < 950) { s_num(d, (mm + 50) / 100 * 10, max); s_cat(d, " cm", max); }
    else if (mm < 9950) { uint32_t q = (mm + 50) / 100; s_num(d, q / 10, max); if (q % 10) { s_cat(d, ",", max); s_num(d, q % 10, max); } s_cat(d, " m", max); }
    else { s_num(d, (mm + 500) / 1000, max); s_cat(d, " m", max); }
}
static void s_db(char *d, int32_t q8, int max) { char u[16]; u[0] = 0; obs_meta_num(u, sizeof u, (q8 * 10 + (q8 < 0 ? -128 : 128)) / 256, 1); if (q8 < 0 && u[0] == '-') { s_cat(d, "\342\210\222", max); s_cat(d, u + 1, max); } else s_cat(d, u, max); }   /* SOMA_1069_OBS_POSICION: dB con un decimal */
static void s_hace(char *d, uint64_t ms, int max)
{
    uint64_t s = ms / 1000;
    if (s < 5) { s_cat(d, "ahora", max); return; }
    s_cat(d, "hace ", max);
    if (s < 60) { s_num(d, (int64_t)s, max); s_cat(d, " s", max); } else if (s < 3600) { s_num(d, (int64_t)(s / 60), max); s_cat(d, " min", max); }
    else { s_num(d, (int64_t)(s / 3600), max); s_cat(d, " h ", max); s_num(d, (int64_t)(s / 60 % 60), max); s_cat(d, " min", max); }
}
static void s_dura(char *d, int64_t s, int max)
{
    if (s < 60) { s_num(d, s, max); s_cat(d, " s", max); return; }
    int64_t m = (s + 30) / 60;
    if (m < 60) { s_num(d, m, max); s_cat(d, " min", max); }
    else if (m < 2880) { s_num(d, m / 60, max); s_cat(d, " h", max); if (m % 60) { s_cat(d, " ", max); s_num(d, m % 60, max); s_cat(d, " min", max); } }
    else { s_num(d, m / 1440, max); s_cat(d, " d\303\255as", max); }
}
struct cuando { int a, m, d, hh, mm; int64_t dia; };
static struct cuando cuando(int64_t utc)
{
    int64_t t = utc + (int64_t)hora_desfase_en(utc / 60) * 60; struct cuando c;
    c.dia = t / 86400; int64_t s = t % 86400; c.hh = (int)(s / 3600); c.mm = (int)(s / 60 % 60);
    int64_t z = c.dia + 719468, era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    c.d = (int)(doy - (153 * mp + 2) / 5 + 1); c.m = (int)(mp < 10 ? mp + 3 : mp - 9); c.a = (int)(yoe + era * 400 + (c.m <= 2));
    return c;
}
static void s_hora(char *d, const struct cuando *c, int max) { s_num(d, c->hh, max); s_cat(d, ":", max); s_dos(d, c->mm, max); }
static void s_dia(char *d, const struct cuando *c, int max)
{
    struct cuando h = cuando(hora_utc_seg());
    if (c->dia == h.dia) { s_cat(d, "Hoy", max); return; }
    if (c->dia == h.dia - 1) { s_cat(d, "Ayer", max); return; }
    s_num(d, c->d, max); s_cat(d, "/", max); s_num(d, c->m, max); s_cat(d, "/", max); s_num(d, c->a, max);
}
static void mensaje(const char *s, uint32_t col) { s_cpy(g_msg, s, sizeof g_msg); g_msg_col = col; g_msg_t = timer_get_uptime_ms(); }

/* ---------------------------------------------------------------- el radar */
static const uint32_t ZOOM[] = { 0, 5000, 10000, 20000, 50000, 100000, 200000 };
#define NZOOM ((int)(sizeof ZOOM / sizeof ZOOM[0]))
/* SOMA_1071_OBS_PLANO: elegir un piso descarta lo de los demas en todas las vistas (antes solo lo dejaba en penumbra). Del que no se sabe la
 * altura no se puede decir en que piso esta: se cuenta en el del equipo, que es donde se dibuja, salvo que se pida solo lo medido */
static int g_piso = 9, g_piso_sin = 1;                            /* el piso que se quiere mirar (9: todos); y si valen los de altura sin medir */
static int en_piso(const struct obs_fila *f)
{
    if (g_piso == 9 || !g_s.pisos_ver) return 1;
    if (!f->alto_ok) return g_piso == 0 && g_piso_sin;
    return f->piso == g_piso || (f->alto_ok == 1 && f->piso == -g_piso);
}
static int se_ve0(const struct obs_fila *f)
{
    if (!f->presente) return 0;
    if (f->tipo == OBS_T_WIFI) return (g_filtro & 1) != 0;
    if (f->dir == OBS_D_ROTATORIA && !f->conocido) return (g_filtro & 2) && (g_filtro & 4);
    return (g_filtro & 2) != 0;
}
static int se_ve(const struct obs_fila *f) { return se_ve0(f) && en_piso(f) && (g_s.foco < 2 || f->en_foco); }   /* SOMA_1074_OBS_FOCO: con una habitacion, un piso o una zona enfocados, solo lo de dentro */
static const struct obs_fila *fila(int i) { for (int k = 0; k < g_nf; k++) if (g_f[k].i == i) return &g_f[k]; return 0; }
static int cabeza(int k)                                         /* de las redes de un mismo router se ensena una: la primera (la mas cercana) */
{
    if (g_f[k].tipo != OBS_T_WIFI || g_f[k].conocido) return 1;
    for (int j = 0; j < g_nf; j++) if (j != k && g_f[j].tipo == OBS_T_WIFI && g_f[j].presente && g_f[j].grupo == g_f[k].grupo && (g_f[j].conocido || j < k)) return 0;
    return 1;
}
static int angulo_de(const struct obs_fila *f)                   /* grados: el medido o, si no se sabe, uno fijo repartido */
{
    if (f->rumbo >= 0) return f->rumbo;
    return (int)((uint32_t)f->i * 2215u / 16u + 25u) % 360;             /* el angulo de oro: siempre el mismo y bien separados */
}
struct rec { int x, y, w, h; };
static struct tablas { struct zona z[NZ]; struct pos pos[NF]; struct rec R[NF * 2 + 8]; struct obs_linea l[32]; struct obs_dif d[40]; struct obs_calculo c;
    int16_t X[NF], Y[NF], F[NF], O[NF]; uint8_t V[NF]; struct obs_muestra m[OBS_HIST]; struct obs_pt pt[24]; } *g_t;   /* SOMA_1068_OBS_METADATOS: se piden al abrir la ventana */
static int libre(const struct rec *r, int n, int x, int y, int w, int h) { for (int i = 0; i < n; i++) if (x < r[i].x + r[i].w && r[i].x < x + w && y < r[i].y + r[i].h && r[i].y < y + h) return 0; return 1; }
static uint32_t g_alc;                                           /* SOMA_1070_OBS_ESFERA: hasta donde llega lo que se dibuja (plano o esfera) */
static int g_3d = 1, g_yaw2 = 50, g_pitch2 = 48, g_arr, g_arr_x, g_arr_y, g_arr_mov;   /* la esfera: giro e inclinacion en medios grados; si se esta arrastrando */
/* los nombres que quepan junto a cada emisor (X, Y, V: donde ha quedado cada uno) */
/* SOMA_1070_OBS_ESFERA: el color de los pisos de arriba, de los de abajo y del propio */
#define C_PARRIBA 0x005EEAD4
#define C_PABAJO  0x00C4B5FD
#define C_PMIO    0x007DA2E8
static void nombres_radar(int x, int y, int w, int h, struct rec *R, int nr)
{
    int16_t *X = g_t->X, *Y = g_t->Y; uint8_t *V = g_t->V;
    for (int vuelta = 0; vuelta < 3; vuelta++) for (int k = 0; k < g_nf; k++) {   /* los nombres que quepan: primero el elegido, luego los conocidos, luego los cercanos */
        if (!V[k]) continue;
        const struct obs_fila *f = &g_f[k]; int foco = f->i == g_sel || encima(Z_EMISOR, f->i), p = foco ? 0 : f->conocido ? 1 : 2; if (p != vuelta) continue;
        if (p == 2 && f->dir == OBS_D_ROTATORIA && f->tipo != OBS_T_WIFI) continue;
        char t[64]; int a = corta(f->titulo, t, sizeof t, 11, p < 2, 130), lw = a + 14, lh = foco ? 34 : 18, r = f->conocido || f->tipo == OBS_T_WIFI || f->clase ? 21 : 11;
        char m[16]; m[0] = 0; s_dist(m, f->dist_mm, sizeof m); if (foco && tw(m, 10, 0) + 14 > lw) lw = tw(m, 10, 0) + 14;
        int sx[4] = { X[k] - lw / 2, X[k] - lw / 2, X[k] + r, X[k] - r - lw }, sy[4] = { Y[k] + r, Y[k] - r - lh, Y[k] - lh / 2, Y[k] - lh / 2 }, q = 0;
        for (; q < 4; q++) if (sx[q] >= x + 2 && sx[q] + lw <= x + w - 2 && sy[q] >= y && sy[q] + lh <= y + h && libre(R, nr, sx[q], sy[q], lw, lh)) break;
        if (q == 4) { if (!foco) continue; q = 0; if (sx[0] < x + 2) sx[0] = x + 2; if (sx[0] + lw > x + w - 2) sx[0] = x + w - 2 - lw; if (sy[0] + lh > y + h) { sy[0] = sy[1]; } }
        R[nr++] = (struct rec){ sx[q], sy[q], lw, lh };
        caja(sx[q], sy[q], lw, lh, 8, AL(foco ? 0xF0 : 0xA0, foco ? 0x00152036 : 0x00081222));
        txc(sx[q], lw, sy[q], foco ? 20 : 18, t, 11, foco ? 0x00FFFFFF : f->conocido ? C_TXT : C_DIM, p < 2);
        if (foco) txc(sx[q], lw, sy[q] + 16, 16, m, 10, color_de(f), 0);
    }
}
#ifdef OBS_CASA
static struct obs_hab g_h[OBS_HAB_MAX]; static int g_nh, g_hab_ver = 1;   /* SOMA_1071_OBS_PLANO: las habitaciones del lugar de ahora, y si se dibujan en la esfera */
static int g_ca_sel = -1, g_ca_nueva;                             /* en la vista Casa: la elegida; si se esta dibujando una nueva */
#define CA_LIBRE (g_ca_sel < 0 && !g_ca_nueva)
static int g_foco_pinta; static void pinta_foco(int x, int y);    /* SOMA_1074_OBS_FOCO */
#else
#define CA_LIBRE 1
#endif
static void mandos_radar(int x, int y, int w, int h, int cx, int cy)
{
    /* lo que se ve: los filtros, arriba a la izquierda; el alcance, abajo a la derecha */
    char t[40]; int fx = x + 4, fy = y + 4;
    t[0] = 0; s_cat(t, "Wi-Fi ", sizeof t); s_num(t, g_s.n_wifi, sizeof t); fx += ficha_chip(fx, fy, t, g_filtro & 1, C_WIFI, Z_FILTRO, 1) + 6;
    t[0] = 0; s_cat(t, "Bluetooth ", sizeof t); s_num(t, g_s.n_bt, sizeof t); ficha_chip(fx, fy, t, (g_filtro & 2) != 0, C_BT, Z_FILTRO, 2); fx = x + 4;
    t[0] = 0; s_cat(t, "An\303\263nimos ", sizeof t); s_num(t, g_s.n_anon, sizeof t); ficha_chip(fx, fy + 32, t, (g_filtro & 4) != 0, C_FAINT, Z_FILTRO, 4);
    int zx = x + w - 34, zy = y + h - 70;
    boton(zx, zy, 30, 30, I_MAS, "", 0, Z_ZOOM, 1); { int en = encima(Z_ZOOM, -1); caja(zx, zy + 36, 30, 30, 11, FF(en ? 0x00243352 : 0x001A2741)); borde(zx, zy + 36, 30, 30, 11, FF(0x002B3C5E)); L(zx + 10, zy + 51, zx + 20, zy + 51, 26, FF(0x00FFFFFF)); zona(zx, zy + 36, 30, 30, Z_ZOOM, -1); }
    if (g_3d != 2) { t[0] = 0; s_cat(t, "Hasta ", sizeof t); s_dist(t, g_alc, sizeof t); txd(x + w - 4, zy - 22, 18, t, 10, C_FAINT, 0); }
    if (g_3d != 2 || (w >= 760 && CA_LIBRE)) {   const char *q = g_3d == 2 ? "Arrastra para mover el plano" : g_3d ? "Arrastra para girar \302\267 el palo es la altura" : g_s.hay_rumbos ? "? Direcci\303\263n sin medir" : "La distancia es medida; la direcci\303\263n, no"; int a = tw(q, 10, 0) + 20; caja(x + 4, y + h - 26, a, 22, 11, AL(0xC0, 0x00131D31)); txc(x + 4, a, y + h - 26, 22, q, 10, C_DIM, 0); }
#ifdef OBS_CASA
    if (g_foco_pinta) pinta_foco(x + 4, y + (g_3d == 2 ? 96 : 68));           /* SOMA_1074_OBS_FOCO */
#endif
    if (!g_nf && g_s.on) { caja(cx - 130, cy + 60, 260, 30, 15, AL(0xE0, C_CARD2)); txc(cx - 130, 260, cy + 60, 30, "Escuchando\342\200\246 los primeros llegan enseguida", 11, C_DIM, 0); }
    /* SOMA_1070_OBS_ESFERA: en plano o en el espacio; y, en el espacio, desde donde se mira */
#ifdef OBS_CASA
    { int x0 = x + w - 4 - 214, a = ficha_chip(x0, y + 4, "Esfera", g_3d == 1, C_CON, Z_VISTA3D, 1); a += 6 + ficha_chip(x0 + a + 6, y + 4, "Plano", !g_3d, C_CON, Z_VISTA3D, 0); ficha_chip(x0 + a + 6, y + 4, "Casa", g_3d == 2, C_CON, Z_VISTA3D, 6);   /* SOMA_1071_OBS_PLANO */
      if (g_3d) ficha_chip(x0, y + 36, g_s.pisos_ver ? "Pisos: a la vista" : "Pisos: ocultos", g_s.pisos_ver, C_PARRIBA, Z_VISTA3D, 5);
      if (g_3d == 1 && g_nh) ficha_chip(x0, y + 68, g_hab_ver ? "Habitaciones: a la vista" : "Habitaciones: ocultas", g_hab_ver, C_PMIO, Z_VISTA3D, 7); }
#else
    { int a = ficha_chip(x + w - 4 - 150, y + 4, "Esfera", g_3d, C_CON, Z_VISTA3D, 1); ficha_chip(x + w - 4 - 150 + a + 6, y + 4, "Plano", !g_3d, C_CON, Z_VISTA3D, 0);
      if (g_3d) ficha_chip(x + w - 4 - 150, y + 36, g_s.pisos_ver ? "Pisos: a la vista" : "Pisos: ocultos", g_s.pisos_ver, C_PARRIBA, Z_VISTA3D, 5); }
#endif
    if (g_3d == 1 && w >= 560) { int fx2 = cx - 150; fx2 += ficha_chip(fx2, y + h - 28, "Inclinada", g_pitch2 > 10 && g_pitch2 < 170, C_WIFI, Z_VISTA3D, 2) + 6; fx2 += ficha_chip(fx2, y + h - 28, "Desde arriba", g_pitch2 >= 170, C_WIFI, Z_VISTA3D, 3) + 6; ficha_chip(fx2, y + h - 28, "De lado", g_pitch2 <= 10, C_WIFI, Z_VISTA3D, 4); }
}
/* ---------------------------------------------------------------- SOMA_1070_OBS_ESFERA: el radar, en el espacio
 * El equipo en el centro de una esfera. Cada emisor, en su direccion (rumbo y elevacion) y tan lejos del centro como diga su distancia,
 * con la misma escala que el radar plano. El disco del medio es la planta en que se esta; de cada emisor baja (o sube) un palo hasta
 * ese disco: lo que mide el palo es su altura. De quien no se sabe la altura va sobre el disco. Se gira arrastrando.
 * Ejes: X a la derecha, Y al frente, Z arriba. La camara gira alrededor de Z (g_yaw2) y se inclina (g_pitch2: 0 de lado, 90 grados desde arriba). */
static int g_ecx, g_ecy, g_eyaw, g_epit;
static void piso_nombre(char *t, int k, int corto, int max)
{
    t[0] = 0;
    if (corto) { if (!k) s_cat(t, "0", max); else { s_cat(t, k > 0 ? "+" : "\342\210\222", max); s_num(t, (uint32_t)(k < 0 ? -k : k), max); } return; }
    if (!k) s_cat(t, "Tu planta", max);
    else if (k == 1 || k == -1) s_cat(t, k > 0 ? "La de arriba" : "La de abajo", max);
    else { s_num(t, (uint32_t)(k < 0 ? -k : k), max); s_cat(t, k > 0 ? " m\303\241s arriba" : " m\303\241s abajo", max); }
}
struct p3 { int x, y, f; };                                       /* en pantalla (1/16 de pixel) y hacia quien mira (pixeles; > 0 delante) */
static struct p3 proy(int X, int Y, int Z)                        /* en 1/16 de pixel */
{
    int64_t sy = obs_seno(g_eyaw), cy = obs_seno(g_eyaw + 90), sp = obs_seno(g_epit), cp = obs_seno(g_epit + 90);
    int64_t x1 = ((int64_t)X * cy - (int64_t)Y * sy) / 1000, y1 = ((int64_t)X * sy + (int64_t)Y * cy) / 1000;
    struct p3 p; p.x = g_ecx * 16 + (int)x1; p.y = g_ecy * 16 - (int)((y1 * sp + (int64_t)Z * cp) / 1000); p.f = (int)((-y1 * cp + (int64_t)Z * sp) / 16000);
    return p;
}
/* un circulo horizontal de radio r (pixeles) a la altura z; lo de delante, de un color; lo de detras, de otro */
static void aro_h(int r, int z, int g16, uint32_t delante, uint32_t detras)
{
    struct p3 a = proy(0, r * 16, z * 16);
    for (int g = 6; g <= 360; g += 6) { struct p3 b = proy((int)((int64_t)r * 16 * obs_seno(g) / 1000), (int)((int64_t)r * 16 * obs_seno(g + 90) / 1000), z * 16); lin(a.x, a.y, b.x, b.y, g16, a.f + b.f >= 0 ? delante : detras); a = b; }
}
/* un circulo vertical de radio r que pasa por los polos, girado az grados */
static void aro_v(int r, int az, int g16, uint32_t delante, uint32_t detras)
{
    struct p3 a = proy(0, 0, r * 16);
    for (int g = 6; g <= 360; g += 6) { int h = (int)((int64_t)r * 16 * obs_seno(g) / 1000); struct p3 b = proy((int)((int64_t)h * obs_seno(az) / 1000), (int)((int64_t)h * obs_seno(az + 90) / 1000), (int)((int64_t)r * 16 * obs_seno(g + 90) / 1000)); lin(a.x, a.y, b.x, b.y, g16, a.f + b.f >= 0 ? delante : detras); a = b; }
}
/* SOMA_1070_OBS_ESFERA: un piso que no es el del equipo. Con la escala del radar (que aprieta lo lejano) un suelo plano se ve como un cuenco:
 * cada punto del piso va donde iria un emisor que estuviera alli, a d metros en horizontal y H de altura. */
static struct p3 p_piso(int64_t H, uint32_t d, int az, int R0, int Rr)
{
    uint32_t ro = obs_pos_raiz((uint64_t)d * d + (uint64_t)(H * H)); if (!ro) ro = 1;
    int64_t r = (int64_t)obs_radar_escala(ro, g_alc, R0, Rr) * 16, rh = r * d / ro, z = r * H / (int64_t)ro;
    return proy((int)(rh * obs_seno(az) / 1000), (int)(rh * obs_seno(az + 90) / 1000), (int)z);
}
static void pinta_piso(int k, int R0, int Rr, const uint32_t *mm, int na)
{
    int64_t H = (int64_t)k * g_s.alto_planta_mm, Ha = H < 0 ? -H : H; if (Ha + 500 >= g_alc) return;
    uint32_t col = k > 0 ? C_PARRIBA : C_PABAJO, dmax = obs_pos_raiz((uint64_t)g_alc * g_alc - (uint64_t)(Ha * Ha));
    int fuerte = g_piso == k, a1 = fuerte ? 0xB0 : g_piso == 9 ? 0x58 : 0x30, a2 = fuerte ? 0x60 : g_piso == 9 ? 0x2C : 0x18;
    for (int i = 0; i <= na; i++) {                                 /* los mismos anillos de distancia que en la planta del equipo, y el borde */
        uint32_t d = i < na ? mm[i] : dmax; if (i < na && d + 400 >= dmax) continue;
        uint32_t ro = obs_pos_raiz((uint64_t)d * d + (uint64_t)(Ha * Ha)); if (!ro) ro = 1;
        int64_t r = obs_radar_escala(ro, g_alc, R0, Rr);
        aro_h((int)(r * d / ro), (int)(r * H / (int64_t)ro), i == na ? 20 : 12, AL(a1, col), AL(a2, col));
    }
    for (int az = 0; az < 360; az += 90) {                          /* cuatro costillas, para que se vea la forma */
        struct p3 a = p_piso(H, 0, az, R0, Rr);
        for (int j = 1; j <= 12; j++) { struct p3 b = p_piso(H, (uint32_t)((uint64_t)dmax * j * j / 144), az, R0, Rr); lin(a.x, a.y, b.x, b.y, 12, AL(a.f + b.f >= 0 ? a1 : a2, col)); a = b; }
    }
    { struct p3 c = p_piso(H, 0, 0, R0, Rr); disco(c.x / 16, c.y / 16, 3, AL(a1, col)); }
}
/* la lista de pisos, a la izquierda: de arriba abajo, como los botones de un ascensor. Tocar uno descarta lo de los demas */
static void pinta_pisos(int x, int cy, int hueco)
{
    int n = g_s.pisos_arriba + g_s.pisos_abajo + 1, corto = hueco < 136, aw = corto ? 46 : 128, y0 = cy - (n * 30 - 4) / 2;
    tx(x + 2, y0 - 20, 16, corto ? "Pisos" : "Pisos \302\267 toca uno", 10, C_FAINT, 0);
    for (int k = g_s.pisos_arriba, f = 0; k >= -g_s.pisos_abajo; k--, f++) {
        int yy = y0 + f * 30, on = g_piso == k, en = encima(Z_PISO, k + 4), cuantos = 0; uint32_t col = k > 0 ? C_PARRIBA : k < 0 ? C_PABAJO : C_PMIO;
        for (int j = 0; j < g_nf; j++) if (se_ve0(&g_f[j]) && g_f[j].alto_ok && (g_f[j].piso == k || (g_f[j].alto_ok == 1 && g_f[j].piso == -k))) cuantos++;
        caja(x, yy, aw, 26, 13, on ? AL(0x38, col) : FF(en ? 0x001D2A45 : 0x00131D31)); borde(x, yy, aw, 26, 13, on ? AL(0xB0, col) : FF(0x00263654));
        fb_fill_rect((uint32_t)(x + 9), (uint32_t)(yy + 12), 10, 2, col);
        char t[28], u[8]; piso_nombre(t, k, corto, sizeof t); tx(x + 24, yy + 4, 18, t, 10, on ? C_TXT : C_DIM, on);
        if (cuantos && !corto) { u[0] = 0; s_num(u, (uint32_t)cuantos, sizeof u); txd(x + aw - 10, yy + 4, 18, u, 10, col, 1); }
        zona(x, yy, aw, 26, Z_PISO, k + 4);
    }
    if (g_piso == 0 && !corto) {                                    /* en el propio piso: contar o no los que no tienen altura medida */
        int yy = y0 + n * 30 + 4, sin = 0; char t[40]; for (int j = 0; j < g_nf; j++) if (se_ve0(&g_f[j]) && !g_f[j].alto_ok) sin++;
        t[0] = 0; s_num(t, sin, sizeof t); s_cat(t, " sin altura medida", sizeof t); tx(x + 2, yy, 16, t, 10, C_FAINT, 0);
        ficha_chip(x, yy + 20, g_piso_sin ? "Se cuentan aqu\303\255" : "No se cuentan", g_piso_sin, C_PMIO, Z_PISO, 20);
    } else if (g_piso != 9 && !corto) tx(x + 2, y0 + n * 30 + 4, 16, "Lo dem\303\241s no se ense\303\261a", 10, C_FAINT, 0);
}
/* en las vistas sin lista de pisos: que se vea que hay uno elegido, y poder quitarlo */
static void aviso_piso(int xd, int y)
{
    if (g_piso == 9 || !g_s.pisos_ver) return;
    char t[48], n[28]; piso_nombre(n, g_piso, 0, sizeof n); t[0] = 0; s_cat(t, "Solo: ", sizeof t); s_cat(t, n, sizeof t); s_cat(t, "  \303\227", sizeof t);
    int w = tw(t, 11, 1) + 24; caja(xd - w, y, w, 26, 13, AL(0x38, C_PMIO)); borde(xd - w, y, w, 26, 13, AL(0xB0, C_PMIO)); txc(xd - w, w, y, 26, t, 11, C_TXT, 1); zona(xd - w, y, w, 26, Z_PISO, g_piso + 4);
}
#ifdef OBS_CASA
#include "camera.h"
#include "obs_mira.h"
#include "obs_casa.inc"
#endif
static void pinta_esfera(int x, int y, int w, int h)
{
    int Rr = (w < h ? w : h) / 2 - 30; if (Rr < 60) Rr = 60;
    int cx = x + w / 2, cy = y + h / 2; g_ecx = cx; g_ecy = cy; g_eyaw = g_yaw2 / 2; g_epit = g_pitch2 / 2;
    uint32_t lejos = g_s.foco == 1 ? 1500 : 5000; for (int k = 0; k < g_nf; k++) if (se_ve(&g_f[k]) && (g_s.foco != 1 || g_f[k].en_foco) && g_f[k].dist_mm > lejos && (g_f[k].rssi > -88 || g_f[k].conocido)) lejos = g_f[k].dist_mm;
    g_alc = g_zoom ? ZOOM[g_zoom] : obs_radar_ajusta(lejos);
    const int R0 = 24;
    /* la esfera y sus lineas */
    disco(cx, cy, Rr + 2, FF(0x00070D1A)); disco(cx, cy, Rr * 7 / 10, AL(0x30, 0x00122040)); arco(cx * 16, cy * 16, (Rr + 1) * 16, 0, 360, 22, FF(0x00263A5E));
    zona(cx - Rr, cy - Rr, 2 * Rr, 2 * Rr, Z_FONDO_MAPA, 0);
    int pisos = g_s.pisos_ver && (g_s.pisos_arriba || g_s.pisos_abajo);
    if (!pisos) for (int e = -60; e <= 60; e += 30) if (e) aro_h((int)((int64_t)Rr * obs_seno(e + 90) / 1000), (int)((int64_t)Rr * obs_seno(e) / 1000), 12, AL(0x50, 0x002B3C5E), AL(0x28, 0x002B3C5E));
    aro_v(Rr, 0, 12, AL(0x60, 0x002B3C5E), AL(0x28, 0x002B3C5E)); aro_v(Rr, 90, 12, AL(0x60, 0x002B3C5E), AL(0x28, 0x002B3C5E));
    { struct p3 a = proy(0, 0, -Rr * 16), b = proy(0, 0, Rr * 16); lin(a.x, a.y, b.x, b.y, 12, AL(0x50, 0x003B5486)); }
    /* la planta en que se esta: los anillos de distancia */
    uint32_t mm[10]; int na = obs_radar_anillos(g_alc, mm, 10), rant = 0;
    if (pisos) for (int k = -g_s.pisos_abajo; k <= g_s.pisos_arriba; k++) if (k) pinta_piso(k, R0, Rr, mm, na);
#ifdef OBS_CASA
    if (g_hab_ver && g_nh) esfera_habs(R0, Rr, pisos);                /* SOMA_1071_OBS_PLANO: las paredes de cada habitacion */
#endif
    for (int i = 0; i < na; i++) {
        int r = obs_radar_escala(mm[i], g_alc, R0, Rr); if (i && r - rant < 22) continue; rant = r;
        aro_h(r, 0, mm[i] >= g_alc ? 26 : 16, FF(mm[i] >= g_alc ? 0x003B5486 : 0x00243858), AL(0x70, 0x00243858));
        char t[16]; t[0] = 0; s_dist(t, mm[i], sizeof t); struct p3 q = proy(0, r * 16, 0); int tq = tw(t, 10, 0);
        if (g_pitch2 > 16) { caja(q.x / 16 - tq / 2 - 5, q.y / 16 - 8, tq + 10, 16, 8, AL(0xD0, 0x000A1426)); txc(q.x / 16 - 30, 60, q.y / 16 - 8, 16, t, 10, C_FAINT, 0); }
    }
    { struct p3 q = proy(0, (Rr + 16) * 16, 0); if (g_s.hay_rumbos || g_s.n_situados) { caja(q.x / 16 - 24, q.y / 16 - 9, 48, 18, 9, FF(0x001B2C4B)); txc(q.x / 16 - 24, 48, q.y / 16 - 9, 18, "frente", 10, C_DIM, 0); }
      if (g_pitch2 < 150) { q = proy(0, 0, (Rr + 12) * 16); txc(q.x / 16 - 30, 60, q.y / 16 - 9, 18, "arriba", 10, C_FAINT, 0); q = proy(0, 0, -(Rr + 12) * 16); txc(q.x / 16 - 30, 60, q.y / 16 - 9, 18, "abajo", 10, C_FAINT, 0); } }
    /* los emisores: cada uno en su sitio; primero los del fondo */
    struct rec *RC = g_t->R; int nr = 0; RC[nr++] = (struct rec){ cx - 20, cy - 20, 40, 40 };
    int16_t *X = g_t->X, *Y = g_t->Y; uint8_t *V = g_t->V; int16_t *F = g_t->F, *O2 = g_t->O; int no = 0;
    for (int k = 0; k < g_nf; k++) {
        const struct obs_fila *f = &g_f[k]; V[k] = 0; int i = f->i; if (i < 0 || i >= NF) continue;
        if (!se_ve(f) || (!cabeza(k) && i != g_sel) || f->dist_mm > g_alc * 3 / 2) continue;
        int az = angulo_de(f), el = f->alto_ok ? f->elev : 0, r = obs_radar_escala(f->dist_mm, g_alc, R0, Rr) * 16;
        int rh = (int)((int64_t)r * obs_seno(el + 90) / 1000);
        struct p3 q = proy((int)((int64_t)rh * obs_seno(az) / 1000), (int)((int64_t)rh * obs_seno(az + 90) / 1000), (int)((int64_t)r * obs_seno(el) / 1000));
        X[k] = (int16_t)(q.x / 16); Y[k] = (int16_t)(q.y / 16); F[k] = (int16_t)q.f; V[k] = 1;
        int j = no++; while (j > 0 && F[O2[j - 1]] > q.f) { O2[j] = O2[j - 1]; j--; }
        O2[j] = (int16_t)k;
    }
    for (int vuelta = 0; vuelta < 2; vuelta++) for (int n = 0; n < no; n++) {     /* el elegido y el senalado, encima */
        int k = O2[n]; const struct obs_fila *f = &g_f[k]; int sel = f->i == g_sel, hov = encima(Z_EMISOR, f->i); if ((sel || hov) != vuelta) continue;
        uint32_t col = color_de(f); int px = X[k], py = Y[k], gordo = f->conocido || f->tipo == OBS_T_WIFI || f->clase, lejos2 = F[k] < -Rr / 5 && !sel && !hov;
        int az = angulo_de(f), el = f->alto_ok ? f->elev : 0, r = obs_radar_escala(f->dist_mm, g_alc, R0, Rr) * 16, rh = (int)((int64_t)r * obs_seno(el + 90) / 1000);
        if (f->alto_ok && (el > 3 || el < -3)) {                              /* el palo hasta la planta en que se esta, y su pie */
            struct p3 pie = proy((int)((int64_t)rh * obs_seno(az) / 1000), (int)((int64_t)rh * obs_seno(az + 90) / 1000), 0);
            lin(pie.x, pie.y, px * 16, py * 16, sel ? 26 : 16, AL(sel || hov ? 0xE0 : 0x80, col)); disco(pie.x / 16, pie.y / 16, 3, AL(0xB0, col));
            if (f->alto_ok == 1) {                                             /* no se sabe si arriba o abajo: tambien, en hueco, donde estaria abajo */
                struct p3 esp = proy((int)((int64_t)rh * obs_seno(az) / 1000), (int)((int64_t)rh * obs_seno(az + 90) / 1000), -(int)((int64_t)r * obs_seno(el) / 1000));
                lin(pie.x, pie.y, esp.x, esp.y, 12, AL(0x60, col)); arco(esp.x, esp.y, (gordo ? 11 : 6) * 16, 0, 360, 18, AL(0xA0, col)); zona(esp.x / 16 - 12, esp.y / 16 - 12, 24, 24, Z_EMISOR, f->i);
            }
        }
        if (gordo) {
            int rr = (sel ? 17 : 14) + (F[k] > Rr / 3 ? 1 : 0) - (lejos2 ? 2 : 0);
            disco(px, py, rr + 6, AL(lejos2 ? 12 : 22, col)); if (sel) disco(px, py, rr + 10, AL(40, col));
            disco(px, py, rr, FF(0x000B1424)); disco(px, py, rr, AL(sel ? 0x90 : lejos2 ? 0x28 : 0x40, col));
            arco(px * 16, py * 16, rr * 16, 0, 360, f->conocido || sel ? 32 : 18, f->conocido || sel ? FF(col) : AL(lejos2 ? 0x60 : 0x90, col));
            icono(icono_de(f), px, py, sel ? 9 : rr > 13 ? 8 : 7, lejos2 ? 0x00B8C4D8 : 0x00FFFFFF);
            if (f->rumbo < 0 && !f->situado && g_s.hay_rumbos) { disco(px - rr + 2, py - rr + 2, 7, FF(0x00334155)); txc(px - rr - 8, 20, py - rr - 6, 16, "?", 10, 0x00FFFFFF, 1); }
            if (f->alto_ok && (f->alto_mm >= 1400 || f->alto_mm <= -1400)) {    /* de otra planta: una punta hacia arriba o hacia abajo (las dos, si no se sabe cual) */
                int bx = px + rr - 2, by = py - rr + 2; disco(bx, by, 8, FF(f->alto_ok == 2 ? 0x000F3D2E : 0x003A2F12));
                uint32_t cf = FF(f->alto_ok == 2 ? C_CON : C_AMBAR);
                if (f->alto_ok == 1 || f->alto_mm > 0) { L(bx - 4, by + (f->alto_ok == 1 ? -1 : 2), bx, by - (f->alto_ok == 1 ? 5 : 3), 22, cf); L(bx, by - (f->alto_ok == 1 ? 5 : 3), bx + 4, by + (f->alto_ok == 1 ? -1 : 2), 22, cf); }
                if (f->alto_ok == 1 || f->alto_mm < 0) { L(bx - 4, by - (f->alto_ok == 1 ? -1 : 2), bx, by + (f->alto_ok == 1 ? 5 : 3), 22, cf); L(bx, by + (f->alto_ok == 1 ? 5 : 3), bx + 4, by - (f->alto_ok == 1 ? -1 : 2), 22, cf); }
            }
            RC[nr++] = (struct rec){ px - rr - 3, py - rr - 3, 2 * rr + 6, 2 * rr + 6 };
        } else { disco(px, py, sel || hov ? 10 : 7, AL(lejos2 ? 16 : 30, col)); disco(px, py, sel || hov ? 6 : lejos2 ? 3 : 4, lejos2 ? AL(0xA0, col) : FF(col)); RC[nr++] = (struct rec){ px - 8, py - 8, 16, 16 }; }
        zona(px - (gordo ? 20 : 11), py - (gordo ? 20 : 11), gordo ? 40 : 22, gordo ? 40 : 22, Z_EMISOR, f->i);
    }
    nombres_radar(x, y, w, h, RC, nr);
    /* el equipo, en el centro */
    disco(cx, cy, 17, FF(0x000B1424)); arco(cx * 16, cy * 16, 17 * 16, 0, 360, 26, FF(g_s.on ? C_CON : C_FAINT)); icono(OC_PC, cx, cy, 9, 0x00FFFFFF);
    mandos_radar(x, y, w, h, cx, cy);
    if (pisos) pinta_pisos(x + 4, cy, cx - Rr - x - 8);
}
static void pinta_radar(int x, int y, int w, int h)
{
    uint64_t now = timer_get_uptime_ms(); int lado = (w < h ? w : h) - 8;
    if (obs_radar_tam(&g_r, lado)) { txc(x, w, y + h / 2, 24, "No hay memoria para dibujar el radar.", 13, C_ROJO, 0); return; }
    uint32_t lejos = g_s.foco == 1 ? 1500 : 5000; for (int k = 0; k < g_nf; k++) if (se_ve(&g_f[k]) && (g_s.foco != 1 || g_f[k].en_foco) && g_f[k].dist_mm > lejos && (g_f[k].rssi > -88 || g_f[k].conocido)) lejos = g_f[k].dist_mm;
    obs_radar_alcance(&g_r, g_zoom ? ZOOM[g_zoom] : obs_radar_ajusta(lejos));
    lado = g_r.lado; int rx = x + (w - lado) / 2, ry = y + (h - lado) / 2, cx = rx + lado / 2, cy = ry + lado / 2;
    const struct obs_fila *s = fila(g_sel); struct obs_banda b; memset(&b, 0, sizeof b);
    if (s && s->presente) { b.hay = 1; b.lo_mm = s->lo_mm; b.hi_mm = s->hi_mm; b.rumbo = s->rumbo; b.abre = s->situado ? s->abre : 20 + (100 - s->rumbo_conf) / 3; b.rgb = color_de(s); }
    int barr = g_s.on && hz_mov_on ? (int)(now % 5000 * 4096 / 5000) : -1;
    obs_radar_pinta(&g_r, barr, &b);
    fb_blit(rx, ry, g_r.px, lado, lado, lado);
    zona(rx, ry, lado, lado, Z_FONDO_MAPA, 0);
    /* las distancias de los anillos */
    uint32_t mm[10]; int na = obs_radar_anillos(g_r.max_mm, mm, 10);
    for (int i = 0; i < na; i++) { int r = obs_radar_px(&g_r, mm[i]); if (i && r - obs_radar_px(&g_r, mm[i - 1]) < 22) continue; char t[16]; t[0] = 0; s_dist(t, mm[i], sizeof t); int q = tw(t, 10, 0); caja(cx - q / 2 - 5, cy - r - 8, q + 10, 16, 8, AL(0xD0, 0x000A1426)); txc(cx - 30, 60, cy - r - 8, 16, t, 10, C_FAINT, 0); }
    if (g_s.hay_rumbos) { caja(cx - 24, ry + 12, 48, 18, 9, FF(0x001B2C4B)); txc(cx - 24, 48, ry + 12, 18, "frente", 10, C_DIM, 0); }
    /* cada uno se desliza hacia su sitio */
    struct rec *R = g_t->R; int nr = 0; R[nr++] = (struct rec){ cx - 20, cy - 20, 40, 40 };
    int16_t *X = g_t->X, *Y = g_t->Y; uint8_t *V = g_t->V;
    int dt = (int)(now - g_t_anim); g_t_anim = now; if (dt > 400) dt = 400;
    for (int k = 0; k < g_nf; k++) {
        const struct obs_fila *f = &g_f[k]; V[k] = 0; int i = f->i; if (i < 0 || i >= NF) continue;
        if (!se_ve(f) || (!cabeza(k) && i != g_sel) || f->dist_mm > g_r.max_mm * 3 / 2) { g_pos[i].ok = 0; continue; }
        int32_t r = obs_radar_px(&g_r, f->dist_mm) * 16, a = angulo_de(f) * 16;
        if (!g_pos[i].ok || !hz_mov_on) { g_pos[i].r16 = r; g_pos[i].a16 = a; g_pos[i].ok = 1; }
        else { int32_t da = (a - g_pos[i].a16 + 8640) % 5760 - 2880; g_pos[i].r16 += (r - g_pos[i].r16) * dt / 500; g_pos[i].a16 = (g_pos[i].a16 + da * dt / 500 + 5760) % 5760; }
        int g = g_pos[i].a16 / 16; X[k] = (int16_t)(cx + g_pos[i].r16 * obs_seno(g) / 16000); Y[k] = (int16_t)(cy - g_pos[i].r16 * obs_seno(g + 90) / 16000); V[k] = 1;
        int q = f->conocido || f->tipo == OBS_T_WIFI || f->clase ? 17 : 8; R[nr++] = (struct rec){ X[k] - q, Y[k] - q, 2 * q, 2 * q };
    }
    for (int vuelta = 0; vuelta < 2; vuelta++) for (int k = g_nf - 1; k >= 0; k--) {   /* el elegido y el senalado, encima */
        if (!V[k]) continue;
        const struct obs_fila *f = &g_f[k]; int sel = f->i == g_sel, hov = encima(Z_EMISOR, f->i); if ((sel || hov) != vuelta) continue;
        uint32_t col = color_de(f); int px = X[k], py = Y[k], gordo = f->conocido || f->tipo == OBS_T_WIFI || f->clase;
        int brillo = 0; if (barr >= 0) { int q = (barr - g_pos[f->i].a16 * 4096 / 5760) & 4095; if (q < 1400) brillo = (1400 - q) * 90 / 1400; }   /* se enciende al pasar el barrido */
        if (gordo) {
            int r = sel ? 18 : 15;
            disco(px, py, r + 7, AL(20 + brillo, col)); if (sel) disco(px, py, r + 11, AL(40, col));
            disco(px, py, r, FF(0x000B1424)); disco(px, py, r, AL(sel ? 0x90 : 0x40, col));
            arco(px * 16, py * 16, r * 16, 0, 360, f->conocido || sel ? 32 : 18, f->conocido || sel ? FF(col) : AL(0x90, col));
            icono(icono_de(f), px, py, sel ? 9 : 8, 0x00FFFFFF);
            if (g_s.hay_rumbos && f->rumbo < 0) { disco(px - r + 2, py - r + 2, 7, FF(0x00334155)); txc(px - r - 8, 20, py - r - 6, 16, "?", 10, 0x00FFFFFF, 1); }
            if (f->nredes > 1) { char t[8]; t[0] = 0; s_num(t, f->nredes, sizeof t); disco(px + r - 2, py - r + 2, 7, FF(0x001E3A5F)); txc(px + r - 12, 20, py - r - 6, 16, t, 9, 0x00FFFFFF, 1); }
        } else { disco(px, py, sel || hov ? 10 : 7, AL(30 + brillo, col)); disco(px, py, sel || hov ? 6 : 4, FF(col)); }
        if (f->tend != OBS_TEND_QUIETO) {                         /* se acerca o se aleja: una punta hacia el centro o hacia fuera */
            int g = g_pos[f->i].a16 / 16 + (f->tend == OBS_TEND_CERCA ? 180 : 0), d = gordo ? 27 : 15, ax = px * 16 + d * 16 * obs_seno(g) / 1000, ay = py * 16 - d * 16 * obs_seno(g + 90) / 1000;
            uint32_t c = FF(f->tend == OBS_TEND_CERCA ? C_CON : C_AMBAR);
            for (int q = -1; q <= 1; q += 2) lin(ax, ay, ax + 7 * 16 * obs_seno(g + 180 + 40 * q) / 1000, ay - 7 * 16 * obs_seno(g + 270 + 40 * q) / 1000, 34, c);
        }
        zona(px - (gordo ? 20 : 11), py - (gordo ? 20 : 11), gordo ? 40 : 22, gordo ? 40 : 22, Z_EMISOR, f->i);
    }
    nombres_radar(x, y, w, h, R, nr);
    /* el equipo, en el centro */
    if (g_s.mov_activo) for (int k = 0; k < 3; k++) { int q = (int)((now / 6 + (uint64_t)k * 100) % 300); arco(cx * 16, cy * 16, (18 + q / 6) * 16, 0, 360, 20, AL((300 - q) * 160 / 300, C_AMBAR)); }
    disco(cx, cy, 17, FF(0x000B1424)); arco(cx * 16, cy * 16, 17 * 16, 0, 360, 26, FF(g_s.on ? C_CON : C_FAINT)); icono(OC_PC, cx, cy, 9, 0x00FFFFFF);
    g_alc = g_r.max_mm; mandos_radar(x, y, w, h, cx, cy);
    if (g_s.pisos_ver && (g_s.pisos_arriba || g_s.pisos_abajo)) pinta_pisos(x + 4, cy, cx - lado / 2 - x - 8);   /* SOMA_1071_OBS_PLANO: elegir piso, tambien en el plano */
}

/* ---------------------------------------------------------------- el giro guiado, encima del radar */
static void pinta_giro(int x, int y, int w, int h)
{
    caja(x, y, w, h, 18, AL(0xE8, 0x00070B14)); zona(x, y, w, h, Z_FONDO_MAPA, 1);
    int cx = x + w / 2, cy = y + h / 2 - 30, r = h / 5; if (r > 110) r = 110;
    txc(x, w, cy - r - 86, 28, "Saber en qu\303\251 direcci\303\263n est\303\241 cada cosa", 18, C_TXT, 1);
    char t[120]; t[0] = 0; s_cat(t, "Paso ", sizeof t); s_num(t, g_s.giro_sector + 1, sizeof t); s_cat(t, " de 8", sizeof t); txc(x, w, cy - r - 56, 20, t, 12, C_DIM, 0);
    for (int k = 0; k < 8; k++) arco(cx * 16, cy * 16, r * 16, 45 * k - 18, 45 * k + 18, 16 * 9, k < g_s.giro_sector ? FF(C_CON) : FF(0x001D2A44));
    int a = 45 * g_s.giro_sector, fin = a - 18 + 36 * g_s.giro_pct / 100; if (fin > a - 18) arco(cx * 16, cy * 16, r * 16, a - 18, fin, 16 * 9, FF(g_s.giro_listo ? C_CON : C_WIFI));
    /* el portatil, visto desde arriba, mirando hacia ese lado */
    int q = r * 48 / 100, sn = obs_seno(a), cs = obs_seno(a + 90);
    #define GX(ax, ay) (cx * 16 + ((ax) * cs - (ay) * sn) * q * 16 / 100000)
    #define GY(ax, ay) (cy * 16 + ((ax) * sn + (ay) * cs) * q * 16 / 100000)
    static const int8_t PT[4][2] = { { -80, -45 }, { 80, -45 }, { 80, 60 }, { -80, 60 } };
    for (int k = 0; k < 4; k++) lin(GX(PT[k][0], PT[k][1]), GY(PT[k][0], PT[k][1]), GX(PT[(k + 1) & 3][0], PT[(k + 1) & 3][1]), GY(PT[(k + 1) & 3][0], PT[(k + 1) & 3][1]), 40, FF(C_TXT));
    lin(GX(-80, -45), GY(-80, -45), GX(80, -45), GY(80, -45), 90, FF(C_WIFI));
    lin(GX(0, -70), GY(0, -70), GX(0, -130), GY(0, -130), 40, FF(C_WIFI)); lin(GX(0, -130), GY(0, -130), GX(-18, -110), GY(-18, -110), 40, FF(C_WIFI)); lin(GX(0, -130), GY(0, -130), GX(18, -110), GY(18, -110), 40, FF(C_WIFI));
    #undef GX
    #undef GY
    int by = cy + r + 34;
    if (g_s.giro_listo) txc(x, w, by, 24, g_s.giro_sector == 7 ? "\302\241Medido! Ya est\303\241n las ocho orientaciones." : "\302\241Medido! Gira un octavo de vuelta a la derecha, con el port\303\241til delante de ti.", 14, C_TXT, 1);
    else txc(x, w, by, 24, "Qu\303\251date quieto, con el port\303\241til delante de ti\342\200\246", 14, C_TXT, 1);
    t[0] = 0; s_cat(t, "Tu cuerpo tapa lo que tienes detr\303\241s: comparando se sabe de d\303\263nde viene cada se\303\261al. O\303\255dos aqu\303\255: ", sizeof t); s_num(t, g_s.giro_oidos, sizeof t);
    txc(x, w, by + 26, 20, t, 11, C_DIM, 0);
    boton(cx - 170, by + 62, 150, 38, -1, "Dejarlo", 0, Z_GIRO_NO, 0);
    boton(cx + 4, by + 62, 190, 38, g_s.giro_sector == 7 ? I_BIEN : I_GIRO, g_s.giro_sector == 7 ? "Terminar" : "Ya he girado", g_s.giro_listo ? 1 : -1, Z_GIRO_SIG, 0);
}

/* ---------------------------------------------------------------- SOMA_1066_OBS_RECORRIDO: medir desde varios sitios, encima del radar */
/* SOMA_1069_OBS_POSICION y SOMA_1070_OBS_ESFERA: los sitios del recorrido guiado. Al empezar y al acabar, el equipo en el suelo y en alto: sin
 * medir a dos alturas no se puede saber si algo esta arriba o abajo. La altura 0 es a la que se lleva el equipo en las manos */
#define GUIA_N 9
static const int16_t GUIA_X[GUIA_N] = { 0, 0, 0, 0, 2000, 2000, -2000, -2000, -2000 }, GUIA_Y[GUIA_N] = { 0, 0, 0, 2000, 2000, 0, 0, 0, 0 }, GUIA_Z[GUIA_N] = { 0, -1000, 900, 0, 0, 0, 0, -1000, 900 };
static void pinta_recorrido(int x, int y, int w, int h)
{
    caja(x, y, w, h, 18, AL(0xF0, 0x00070B14)); zona(x, y, w, h, Z_FONDO_MAPA, 1);
    int cx = x + w / 2, g = h - 250; if (g > w - 60) g = w - 60; if (g > 330) g = 330; if (g < 120) g = 120; g &= ~1;
    int gx = cx - g / 2, gy = y + 84, n = g_s.rec_n, aqui = n - 1; char t[150];
    if (g_guia >= 0 && g_guia < GUIA_N - 1 && g_s.rec_listo) { g_plan_x = GUIA_X[g_guia + 1]; g_plan_y = GUIA_Y[g_guia + 1]; }   /* guiado: la marca, donde toca ir */
    for (int k = 0; k < n; k++) if (g_s.rec_p[k].x == g_plan_x && g_s.rec_p[k].y == g_plan_y) aqui = -2;   /* el sitio marcado ya esta medido */
    txc(x, w, y + 18, 28, "Medir desde varios sitios", 18, C_TXT, 1);
    txc(x, w, y + 48, 20, "Sin girarte: mira siempre hacia el mismo lado que al empezar.", 12, C_DIM, 0);
    int32_t lim = 3000; for (int k = 0; k < n; k++) { int32_t a = g_s.rec_p[k].x < 0 ? -g_s.rec_p[k].x : g_s.rec_p[k].x, b = g_s.rec_p[k].y < 0 ? -g_s.rec_p[k].y : g_s.rec_p[k].y; if (a + 2000 > lim) lim = a + 2000; if (b + 2000 > lim) lim = b + 2000; }
    { int32_t a = g_plan_x < 0 ? -g_plan_x : g_plan_x, b = g_plan_y < 0 ? -g_plan_y : g_plan_y; if (a + 1000 > lim) lim = a + 1000; if (b + 1000 > lim) lim = b + 1000; }
    caja(gx, gy, g, g, 14, FF(0x000B1424));
    #define MX(v) (gx + g / 2 + (int)((int64_t)(v) * (g / 2 - 10) / lim))
    #define MY(v) (gy + g / 2 - (int)((int64_t)(v) * (g / 2 - 10) / lim))
    for (int32_t m = -lim + lim % 1000; m <= lim; m += 1000) { fb_fill_rect((uint32_t)MX(m), (uint32_t)(gy + 6), 1, (uint32_t)(g - 12), m ? 0x00172238 : 0x002A3B5C); fb_fill_rect((uint32_t)(gx + 6), (uint32_t)MY(m), (uint32_t)(g - 12), 1, m ? 0x00172238 : 0x002A3B5C); }
    caja(cx - 28, gy + 6, 56, 18, 9, FF(0x001B2C4B)); txc(cx - 28, 56, gy + 6, 18, "frente \342\206\221", 10, C_DIM, 0);
    tx(gx + 8, gy + g - 20, 16, "cada cuadro, 1 m", 9, C_FAINT, 0);
    for (int k = 0; k + 1 < n; k++) L(MX(g_s.rec_p[k].x), MY(g_s.rec_p[k].y), MX(g_s.rec_p[k + 1].x), MY(g_s.rec_p[k + 1].y), 20, AL(0x70, C_CON));
    for (int k = 0; k < n; k++) {
        int px = MX(g_s.rec_p[k].x), py = MY(g_s.rec_p[k].y) - g_s.rec_p[k].z / 70, ult = k == n - 1;   /* SOMA_1070_OBS_ESFERA: los medidos a otra altura, un poco mas arriba o mas abajo */ uint32_t col = ult && !g_s.rec_listo ? C_WIFI : C_CON;
        disco(px, py, 11, FF(0x000B1424)); disco(px, py, 9, AL(0x50, col)); arco(px * 16, py * 16, 10 * 16, 0, ult ? 360 * g_s.rec_pct / 100 : 360, 34, FF(col));
        char u[4]; u[0] = 0; s_num(u, k + 1, sizeof u); txc(px - 10, 20, py - 8, 16, u, 10, 0x00FFFFFF, 1);
    }
    if (aqui != -2) { int px = MX(g_plan_x), py = MY(g_plan_y); arco(px * 16, py * 16, 12 * 16, 0, 360, 30, FF(C_AMBAR)); L(px - 4, py, px + 4, py, 26, FF(C_AMBAR)); L(px, py - 4, px, py + 4, 26, FF(C_AMBAR)); }
    #undef MX
    #undef MY
    int sy = gy + g + 12, mueve = aqui != -2;
    if (g_guia >= 0) {                                               /* SOMA_1069_OBS_POSICION: guiado: el programa dice adonde ir y nadie escribe nada */
        static const char *const PASO[GUIA_N] = { "", "Deja el port\303\241til en el suelo", "Ahora lev\303\241ntalo por encima de tu cabeza", "C\303\263gelo normal y da 3 pasos largos hacia delante", "Ahora 3 pasos largos a tu derecha", "Ahora 3 pasos largos hacia atr\303\241s", "Y 6 pasos largos a tu izquierda", "Aqu\303\255, d\303\251jalo otra vez en el suelo", "Y lev\303\241ntalo por encima de tu cabeza" };
        int ult = g_guia >= GUIA_N - 1;
        const char *a2 = !g_s.rec_listo ? "Midiendo aqu\303\255\342\200\246 qu\303\251date quieto" : ult ? "Hecho: ya se puede situar todo" : PASO[g_guia + 1];
        txc(x, w, sy, 24, a2, 15, g_s.rec_listo && !ult ? C_AMBAR : C_TXT, 1);
        t[0] = 0; s_cat(t, "Paso ", sizeof t); s_num(t, g_guia + 1, sizeof t); s_cat(t, " de 9 \302\267 un paso largo son unos 70 cm \302\267 sin girar el port\303\241til", sizeof t); txc(x, w, sy + 26, 18, t, 11, C_DIM, 0);
        int by2 = sy + 56;
        if (!ult) boton(cx - 110, by2, 220, 38, I_BIEN, "Ya estoy ah\303\255", g_s.rec_listo ? 1 : -1, Z_GUIA_SIG, 0); else boton(cx - 110, by2, 220, 38, I_BIEN, "Terminar", g_s.rec_listo ? 1 : -1, Z_REC_FIN, 0);
        boton(cx - 158, by2 + 48, 150, 34, -1, "Dejarlo", 0, Z_REC_NO, 0);
        if (g_guia >= 6 && !ult) boton(cx + 8, by2 + 48, 150, 34, -1, "Terminar ya", g_s.rec_listo ? 0 : -1, Z_REC_FIN, 0); else boton(cx + 8, by2 + 48, 150, 34, -1, "Hacerlo a mi manera", 0, Z_GUIA_NO, 0);
        return;
    }
    const char *a = !g_s.rec_listo ? "Midiendo aqu\303\255\342\200\246 qu\303\251date quieto" : mueve ? "Si ya est\303\241s en la marca amarilla, pulsa Medir aqu\303\255" : n >= OBS_MAX_PUNTOS ? "Ya no caben m\303\241s puntos" : "Punto medido. Camina a otro sitio y marca d\303\263nde est\303\241s";
    txc(x, w, sy, 22, a, 14, C_TXT, 1);
    t[0] = 0; s_cat(t, "Puntos: ", sizeof t); s_num(t, n, sizeof t); s_cat(t, g_s.rec_vale ? " \302\267 ya se puede terminar (con 5 o m\303\241s sale mejor)" : n < 3 ? " \302\267 hacen falta 3, y que no est\303\251n en l\303\255nea" : " \302\267 est\303\241n en l\303\255nea: mu\303\251vete tambi\303\251n hacia un lado", sizeof t);
    txc(x, w, sy + 24, 18, t, 11, g_s.rec_vale ? C_CON : C_DIM, 0);
    static const uint8_t F[4] = { I_IZQ, I_LEJOS, I_CERCA, I_DER }; int py = sy + 52, px = cx - 4 * 23 - 60;
    tx(px - tw("Me he movido 1 m", 11, 0) - 12 < x + 8 ? x + 8 : px - tw("Me he movido 1 m", 11, 0) - 12, py, 36, w > 620 ? "Me he movido 1 m" : "", 11, C_DIM, 0);
    for (int k = 0; k < 4; k++) boton(px + k * 46, py, 40, 36, F[k], "", 0, Z_REC_MOV, k);
    boton(px + 4 * 46 + 8, py, 130, 36, I_BIEN, "Medir aqu\303\255", mueve && g_s.rec_listo && n < OBS_MAX_PUNTOS ? 1 : -1, Z_REC_MIDE, 0);
    int by = py + 48; boton(cx - 158, by, 150, 36, -1, "Dejarlo", 0, Z_REC_NO, 0); boton(cx + 8, by, 150, 36, I_BIEN, "Terminar", g_s.rec_vale && g_s.rec_listo ? (mueve ? 0 : 1) : -1, Z_REC_FIN, 0);
}

/* ---------------------------------------------------------------- el panel: resumen o ficha */
static int dato(int x, int y, int w, const char *k, const char *v);
static int ficha_chip(int x, int y, const char *s, int on, uint32_t col, int a, int id);
/* ---------------------------------------------------------------- SOMA_1069_OBS_POSICION: los calculos, para quien quiera verlos */
static void s_donde(char *t, int32_t x, int32_t y, int max)
{
    s_dist(t, (uint32_t)(x < 0 ? -x : x), max); s_cat(t, x < 0 ? " a la izq., " : " a la dcha., ", max);
    s_dist(t, (uint32_t)(y < 0 ? -y : y), max); s_cat(t, y < 0 ? " detr\303\241s" : " delante", max);
}
static void pinta_calculos(int x, int y, int w, int h)
{
    struct obs_calculo *c = &g_t->c; obs_srv_calculo(c); char t[160], u[48]; const int G = OBS_POS_G;
    caja(x, y, w, h, 18, FF(0x00070B14)); zona(x, y, w, h, Z_FONDO_MAPA, 1);
    txc(x, w, y + 14, 26, "C\303\263mo se calcula d\303\263nde est\303\241s", 17, C_TXT, 1);
    simbolo(I_X, x + w - 26, y + 26, 6, encima(Z_CALC, 0) ? C_TXT : C_FAINT); zona(x + w - 44, y + 8, 36, 36, Z_CALC, 0);
    int g = h - 170; if (g > w * 40 / 100) g = w * 40 / 100; if (g > 384) g = 384; g = g / G * G; if (g < 96) g = 96;
    int gx = x + 22, gy = y + 58, px = g / G;
    caja(gx - 5, gy - 5, g + 10, g + 10, 10, FF(0x000B1424));
    if (c->hay == 2 && c->celda > 0) {
        int64_t lado = (int64_t)c->celda * G;
        #define MX(v) (gx + (int)(((int64_t)(v) - c->gx0) * g / lado))
        #define MY(v) (gy + g - (int)(((int64_t)(v) - c->gy0) * g / lado))
        #define DEN(vx, vy) ((vx) >= c->gx0 && (vx) < c->gx0 + lado && (vy) >= c->gy0 && (vy) < c->gy0 + lado)
        for (int j = 0; j < G; j++) for (int i = 0; i < G; i++) { int v = c->mapa[j * G + i]; if (v > 5) fb_fill_rect_alpha(gx + i * px, gy + (G - 1 - j) * px, px, px, AL(30 + v * 190 / 255, C_WIFI)); }
        for (int k = 0; k < c->n_puntos; k++) if (c->pt[k].err && DEN(c->pt[k].x, c->pt[k].y)) caja(MX(c->pt[k].x) - 3, MY(c->pt[k].y) - 3, 7, 7, 2, FF(C_CON));
        for (int k = 0; k < c->n_sitios; k++) if (c->s[k].con_pos && DEN(c->s[k].x, c->s[k].y)) { int sx = MX(c->s[k].x), sy = MY(c->s[k].y); disco(sx, sy, 5, FF(C_AMBAR)); corta(c->s[k].nombre, u, sizeof u, 10, 1, 90); tx(sx + 8, sy - 8, 16, u, 10, C_AMBAR, 1); }
        { int ox = MX(c->x), oy = MY(c->y); fb_set_clip(gx - 5, gy - 5, g + 10, g + 10);
          arco(ox * 16, oy * 16, (int)((int64_t)c->r95 * g / lado) * 16, 0, 360, 18, AL(0x90, 0x00FFFFFF)); arco(ox * 16, oy * 16, (int)((int64_t)c->r68 * g / lado) * 16, 0, 360, 26, FF(0x00FFFFFF));
          disco(ox, oy, 5, FF(0x00FFFFFF)); disco(ox, oy, 3, FF(C_CON)); fb_set_clip(x, y, w, h); }
        for (int k = 0; k < c->n_anclas; k++) {
            const struct obs_calc_ancla *a = &c->a[k]; if (!DEN(a->x, a->y)) continue;
            uint32_t col = a->movida ? C_AMBAR : a->oida ? C_WIFI : C_FAINT; int ax = MX(a->x), ay = MY(a->y);
            disco(ax, ay, 10, FF(0x000B1424)); disco(ax, ay, 8, AL(0x60, col)); u[0] = 0; s_num(u, k + 1, sizeof u); txc(ax - 10, 20, ay - 8, 16, u, 10, 0x00FFFFFF, 1);
        }
        #undef MX
        #undef MY
        #undef DEN
        t[0] = 0; s_cat(t, "Lado del mapa: ", sizeof t); s_dist(t, (uint32_t)lado, sizeof t); s_cat(t, " \302\267 arriba, el frente", sizeof t); tx(gx, gy + g + 8, 16, t, 10, C_FAINT, 0);
        tx(gx, gy + g + 24, 16, "Azul: probabilidad. C\303\255rculos: 68 % y 95 %. N\303\272meros: anclas.", 10, C_FAINT, 0);
    } else {
        s_cpy(t, c->hay == 1 ? "Se oyen " : "", sizeof t); if (c->hay == 1) { s_num(t, c->n_oidas, sizeof t); s_cat(t, " de ", sizeof t); s_num(t, c->n_anclas, sizeof t); s_cat(t, " anclas", sizeof t); }
        txc(gx, g, gy + g / 2 - 26, 22, c->hay == 1 ? t : "A\303\272n no hay anclas", 13, C_DIM, 1);
        parrafo(gx + 14, gy + g / 2, g - 28, c->hay == 1 ? "Hacen falta tres que no est\303\251n en l\303\255nea." : "Pulsa Recorrer y sigue los pasos: los routers quedar\303\241n situados y servir\303\241n de anclas.", 11, C_FAINT, 16);
    }
    /* a la derecha: lo que entra y lo que sale */
    int tx0 = gx + g + 26, tw0 = x + w - 22 - tx0, yy = gy - 6; if (tw0 < 200) return;
    tx(tx0, yy, 18, "El modelo", 11, C_WIFI, 1); yy += 19;
    txr(tx0, yy, 18, "P = P0 \342\210\222 10 n log(d) \342\210\222 F\302\267plantas + com\303\272n + error", 11, C_TXT, 0, tw0); yy += 18;
    t[0] = 0; s_cat(t, "n = ", sizeof t); u[0] = 0; obs_meta_num(u, sizeof u, (c->conf.n_q8 * 10 + 128) / 256, 1); s_cat(t, u, sizeof t); s_cat(t, " \302\267 error s = ", sizeof t); s_num(t, (c->conf.sigma_q8 + 128) / 256, sizeof t); s_cat(t, " dB", sizeof t);
    if (c->hay == 2 && c->escala_q8 > 268) { s_cat(t, " (s\302\262 \303\227 ", sizeof t); u[0] = 0; obs_meta_num(u, sizeof u, (c->escala_q8 * 10 + 128) / 256, 1); s_cat(t, u, sizeof t); s_cat(t, ")", sizeof t); }
    s_cat(t, " \302\267 com\303\272n sb = ", sizeof t); s_num(t, (c->conf.sesgo_q8 + 128) / 256, sizeof t); s_cat(t, " dB \302\267 F = ", sizeof t); s_num(t, (c->conf.faf_q8 + 128) / 256, sizeof t); s_cat(t, " dB", sizeof t);
    txr(tx0, yy, 18, t, 10, C_DIM, 0, tw0); yy += 24;
    /* las anclas */
    int c1 = tx0 + tw0 - 196, c2 = tx0 + tw0 - 130, c3 = tx0 + tw0 - 68, c4 = tx0 + tw0, cab = (y + h - 250 - yy) / 19; if (cab > 9) cab = 9; if (cab < 3) cab = 3;
    tx(tx0, yy, 18, "Anclas", 11, C_WIFI, 1); txd(c1, yy, 18, "o\303\255do", 10, C_FAINT, 0); txd(c2, yy, 18, "esperado", 10, C_FAINT, 0); txd(c3, yy, 18, "resto", 10, C_FAINT, 0); txd(c4, yy, 18, "a", 10, C_FAINT, 0); yy += 19;
    for (int k = 0; k < c->n_anclas && k < cab; k++) {
        const struct obs_calc_ancla *a = &c->a[k]; uint32_t col = a->movida ? C_AMBAR : a->oida ? C_TXT : C_FAINT;
        u[0] = 0; s_num(u, k + 1, sizeof u); s_cat(u, " ", sizeof u); tx(tx0, yy, 18, u, 10, C_FAINT, 0); txr(tx0 + 18, yy, 18, a->quien, 11, col, 0, c1 - tx0 - 66);
        if (!a->oida) txd(c4, yy, 18, "no se oye", 10, C_FAINT, 0);
        else {
            t[0] = 0; s_db(t, a->rssi_q8, sizeof t); txd(c1, yy, 18, t, 11, col, 0);
            if (c->hay == 2) { t[0] = 0; s_db(t, a->esp_q8 + c->sesgo_q8, sizeof t); txd(c2, yy, 18, t, 11, C_DIM, 0);
                t[0] = 0; if (a->res_q8 >= 0) s_cat(t, "+", sizeof t); s_db(t, a->res_q8, sizeof t); txd(c3, yy, 18, t, 11, a->movida ? C_AMBAR : (a->res_q8 < 0 ? -a->res_q8 : a->res_q8) > 2 * c->conf.sigma_q8 ? C_AMBAR : C_CON, 0);
                t[0] = 0; s_dist(t, a->d_mm, sizeof t); txd(c4, yy, 18, t, 11, C_DIM, 0); }
        }
        yy += 19;
    }
    if (c->n_anclas > cab) { t[0] = 0; s_cat(t, "y ", sizeof t); s_num(t, c->n_anclas - cab, sizeof t); s_cat(t, " m\303\241s", sizeof t); tx(tx0 + 18, yy, 18, t, 10, C_FAINT, 0); yy += 19; }
    yy += 6;
    if (c->hay == 2) {
        tx(tx0, yy, 18, "El resultado", 11, C_WIFI, 1); yy += 20;
        t[0] = 0; s_donde(t, c->x, c->y, sizeof t); yy = dato(tx0, yy, tw0, "Desde el origen del plano", t) - 3;
        t[0] = 0; s_dist(t, c->r50, sizeof t); s_cat(t, " \302\267 ", sizeof t); s_dist(t, c->r68, sizeof t); s_cat(t, " \302\267 ", sizeof t); s_dist(t, c->r95, sizeof t); yy = dato(tx0, yy, tw0, "A menos de (50, 68 y 95 %)", t) - 3;
        t[0] = 0; u[0] = 0; obs_meta_num(u, sizeof u, (c->chi2_q8 * 10 + 128) / 256, 1); s_cat(t, u, sizeof t); s_cat(t, " con ", sizeof t); s_num(t, c->gl, sizeof t); s_cat(t, c->gl == 1 ? " grado de libertad" : " grados de libertad", sizeof t);
        { int rz = c->chi2_q8 / (c->gl ? c->gl : 1); s_cat(t, rz <= 2 * 256 ? " \302\267 bien" : rz <= 4 * 256 ? " \302\267 regular" : " \302\267 mal", sizeof t); }
        yy = dato(tx0, yy, tw0, "Ajuste (chi\302\262)", t) - 3;
        if (c->cota_mm) { t[0] = 0; s_dist(t, c->cota_mm, sizeof t); yy = dato(tx0, yy, tw0, "Cota de Cram\303\251r-Rao", t) - 3; }
        if (c->conf.plantas) { t[0] = 0; s_cat(t, "esta ", sizeof t); s_num(t, (c->p_planta[1] + 5) / 10, sizeof t); s_cat(t, " % \302\267 arriba ", sizeof t); s_num(t, (c->p_planta[2] + 5) / 10, sizeof t); s_cat(t, " % \302\267 abajo ", sizeof t); s_num(t, (c->p_planta[0] + 5) / 10, sizeof t); s_cat(t, " %", sizeof t); yy = dato(tx0, yy, tw0, "Planta", t) - 3; }
        t[0] = 0; { int np = 0; for (int k = 0; k < c->n_puntos; k++) np += c->pt[k].err != 0; s_num(t, np, sizeof t); } s_cat(t, c->quieto ? " \302\267 ahora quieto: midiendo" : " \302\267 en movimiento", sizeof t); yy = dato(tx0, yy, tw0, "Puntos de medida propios", t) - 3;
    }
    if (c->lugar >= 0) {                                             /* los sitios con nombre de este lugar */
        if (c->sitio >= 0) { s_cpy(t, c->s[c->sitio].nombre, sizeof t); s_cat(t, " \302\267 ", sizeof t); s_num(t, (c->sitio_mil + 5) / 10, sizeof t); s_cat(t, " % \302\267 desajuste ", sizeof t); u[0] = 0; obs_meta_num(u, sizeof u, (c->sitio_rms_q8 * 10 + 128) / 256, 1); s_cat(t, u, sizeof t); s_cat(t, " dB", sizeof t); yy = dato(tx0, yy, tw0, "Sitio reconocido", t); }
        if (c->n_sitios) { int fx = tx0; tx(fx, yy + 4, 22, "Sitios:", 11, C_FAINT, 0); fx += tw("Sitios:", 11, 0) + 8;
            for (int k = 0; k < c->n_sitios; k++) { s_cpy(u, c->s[k].nombre, sizeof u); s_cat(u, " \303\227", sizeof u); if (fx + tw(u, 11, 1) + 30 > tx0 + tw0) break; fx += ficha_chip(fx, yy, u, k == c->sitio, C_AMBAR, Z_SITIO_BORRA, k) + 6; } }
    }
    /* abajo: lo que se puede hacer */
    int by = y + h - 56, bx = x + 22;
    if (g_edit == 3) {
        tx(bx, by - 26, 20, "\302\277C\303\263mo se llama este sitio?", 12, C_TXT, 1); tf_render(&g_tf, bx, by, w - 44 - 250, 40, 1, "Por ejemplo: Sof\303\241", C_TXT); zona(bx, by, w - 44 - 250, 40, Z_CAMPO, 0);
        boton(x + w - 22 - 240, by + 1, 114, 38, -1, "Cancelar", 0, Z_NOMBRE_NO, 0); boton(x + w - 22 - 118, by + 1, 118, 38, I_BIEN, "Guardar", 1, Z_NOMBRE_OK, 0);
    } else if (g_geo_conf) {
        s_cpy(t, "Se enviar\303\241n a un servicio de internet el identificador y la intensidad de ", sizeof t); s_num(t, g_s.geo_n > 24 ? 24 : g_s.geo_n, sizeof t); s_cat(t, " redes Wi-Fi que se oyen aqu\303\255.", sizeof t);
        parrafo(bx, by - 30, w - 44, t, 11, 0x00FCD98A, 16);
        boton(x + w - 22 - 250, by + 1, 118, 38, -1, "No", 0, Z_GEO, 2); boton(x + w - 22 - 124, by + 1, 124, 38, I_BIEN, "S\303\255, preguntar", 1, Z_GEO, 1);
    } else {
        if (g_s.mapa) {
            t[0] = 0;
            if (g_s.geo == 2) { int32_t la = g_s.geo_lat, lo = g_s.geo_lon; u[0] = 0; obs_meta_num(u, sizeof u, (la < 0 ? -la : la) / 10, 5); s_cat(t, u, sizeof t); s_cat(t, la < 0 ? "\302\260 S, " : "\302\260 N, ", sizeof t);
                u[0] = 0; obs_meta_num(u, sizeof u, (lo < 0 ? -lo : lo) / 10, 5); s_cat(t, u, sizeof t); s_cat(t, lo < 0 ? "\302\260 O \302\267 \302\261 " : "\302\260 E \302\267 \302\261 ", sizeof t); s_num(t, g_s.geo_m, sizeof t); s_cat(t, " m", sizeof t); }
            else s_cat(t, g_s.geo == 1 ? "Preguntando\342\200\246" : g_s.geo == 3 ? g_s.geo_porque : "En el mapa: sin preguntar", sizeof t);
            txr(bx, by - 24, 20, t, 11, g_s.geo == 2 ? C_CON : g_s.geo == 3 ? C_AMBAR : C_FAINT, g_s.geo == 2, w - 44);
        }
        int q = 0;
        if (c->lugar >= 0) { boton(bx, by + 1, 190, 38, I_MAS, "Poner nombre a este sitio", 0, Z_SITIO, 0); q = 198; }
        else tx(bx, by + 10, 20, "Guarda este lugar (pesta\303\261a Lugares) para poner nombre a sus sitios.", 10, C_FAINT, 0);
        if (g_s.mapa && c->lugar >= 0) boton(bx + q, by + 1, 170, 38, -1, "Situar en el mapa", g_s.geo == 1 ? -1 : 0, Z_GEO, 0);
        else if (g_s.mapa) boton(x + w - 22 - 300, by + 1, 170, 38, -1, "Situar en el mapa", g_s.geo == 1 ? -1 : 0, Z_GEO, 0);
        boton(x + w - 22 - 118, by + 1, 118, 38, -1, "Cerrar", 1, Z_CALC, 0);
    }
}
static void grafica(int x, int y, int w, int h, const struct obs_fila *f)
{
    struct obs_muestra *m = g_t->m; uint32_t ah = 0; int n = obs_srv_grafica(f->i, m, OBS_HIST, &ah);
    uint32_t col = color_de(f), vent = 1800; caja(x, y, w, h, 12, FF(0x000A1120));
    if (n > 1) { uint32_t d = ah - m[0].t_ds; vent = d < 600 ? 600 : d < 1800 ? 1800 : d < 3600 ? 3600 : 7200; }
    int gx = x + 34, gw = w - 44, gy = y + 10, gh = h - 30, lo = -100, hi = -30;
    for (int v = -90; v <= -40; v += 25) { int yy = gy + (hi - v) * gh / (hi - lo); fb_fill_rect((uint32_t)gx, (uint32_t)yy, (uint32_t)gw, 1, 0x00182338); char t[8]; t[0] = 0; s_num(t, v, sizeof t); txd(gx - 6, yy - 7, 14, t, 9, C_FAINT, 0); }
    int px = 0, py = 0, hay = 0;
    for (int i = 0; i < n; i++) {
        uint32_t d = ah - m[i].t_ds; if (d > vent) { hay = 0; continue; }
        int v = m[i].filt_q8; int xx = (gx + gw) * 16 - (int)((int64_t)gw * 16 * d / vent), yy = gy * 16 + (hi * 256 - v) * gh / ((hi - lo) * 16); if (yy < gy * 16) yy = gy * 16; if (yy > (gy + gh) * 16) yy = (gy + gh) * 16;
        if (hay && m[i].t_ds - m[i - 1].t_ds < 700) {
            for (int c = px / 16; c < xx / 16; c++) { int t = xx > px ? py + (yy - py) * (c * 16 - px) / (xx - px) : yy; fb_fill_rect_alpha(c, t / 16, 1, gy + gh - t / 16, AL(0x26, col)); }
            lin(px, py, xx, yy, 30, FF(col));
        }
        px = xx; py = yy; hay = 1;
    }
    if (hay) disco(px / 16, py / 16, 4, FF(0x00FFFFFF));
    char t[24]; t[0] = 0; s_cat(t, "hace ", sizeof t); s_num(t, vent / 600, sizeof t); s_cat(t, " min", sizeof t); tx(gx, y + h - 18, 14, t, 9, C_FAINT, 0); txd(gx + gw, y + h - 18, 14, "ahora", 9, C_FAINT, 0);
}
static int dato(int x, int y, int w, const char *k, const char *v) { tx(x, y, 22, k, 11, C_FAINT, 0); char t[80]; int a = corta(v, t, sizeof t, 11, 0, w - tw(k, 11, 0) - 12); tx(x + w - a, y, 22, t, 11, C_TXT, 0); return y + 23; }
static void pinta_ficha(int x, int y, int w, int h, const struct obs_fila *f)
{
    uint32_t col = color_de(f); int ix = x + 18, iw = w - 36, yy = y + 18; uint64_t now = timer_get_uptime_ms(); char t[100];
    disco(ix + 22, yy + 22, 22, AL(0x34, col)); icono(icono_de(f), ix + 22, yy + 22, 12, col);
    txr(ix + 56, yy, 24, f->titulo, 16, C_TXT, 1, iw - 84);
    s_cpy(t, obs_clase_nombre(f->clase), sizeof t); if (f->marca[0]) { s_cat(t, " \302\267 ", sizeof t); s_cat(t, f->marca, sizeof t); } txr(ix + 56, yy + 24, 18, t, 11, C_DIM, 0, iw - 60);
    simbolo(I_X, x + w - 22, y + 22, 6, encima(Z_CERRAR, 0) ? C_TXT : C_FAINT); zona(x + w - 38, y + 6, 32, 32, Z_CERRAR, 0);
    yy += 60;
    if (!f->presente) {
        caja(ix, yy, iw, 58, 12, FF(C_CARD2)); tx(ix + 14, yy + 8, 22, "Fuera de la zona", 15, C_AMBAR, 1);
        t[0] = 0; s_cat(t, "La \303\272ltima vez, ", sizeof t); s_hace(t, now - f->ultima_ms, sizeof t); tx(ix + 14, yy + 31, 18, t, 11, C_DIM, 0); yy += 70;
    } else {
        t[0] = 0; s_dist(t, f->dist_mm, sizeof t); int a = tw(t, 32, 1); tx(ix, yy, 40, t, 32, C_TXT, 1);
        const char *q = f->tend == OBS_TEND_CERCA ? "Se acerca" : f->tend == OBS_TEND_LEJOS ? "Se aleja" : "Quieto"; uint32_t qc = f->tend == OBS_TEND_CERCA ? C_CON : f->tend == OBS_TEND_LEJOS ? C_AMBAR : C_DIM;
        int qw = tw(q, 11, 1) + (f->tend ? 38 : 22); if (a + qw + 10 <= iw) { caja(ix + iw - qw, yy + 8, qw, 24, 12, AL(0x26, qc)); if (f->tend) simbolo(f->tend == OBS_TEND_CERCA ? I_CERCA : I_LEJOS, ix + iw - qw + 15, yy + 20, 6, qc); tx(ix + iw - qw + (f->tend ? 27 : 11), yy + 8, 24, q, 11, qc, 1); }
        yy += 42; t[0] = 0; s_cat(t, "Entre ", sizeof t); s_dist(t, f->lo_mm, sizeof t); s_cat(t, " y ", sizeof t); s_dist(t, f->hi_mm, sizeof t); s_cat(t, f->calibrado ? " \302\267 calibrado" : " \302\267 estimaci\303\263n", sizeof t);
        if (f->situado) { t[0] = 0; s_cat(t, "Situado en el recorrido \302\267 \302\261 ", sizeof t); s_dist(t, f->err_mm, sizeof t); }
        tx(ix, yy, 18, t, 11, f->situado ? C_CON : C_DIM, 0);
        { const char *q2 = g_calc_e ? "ocultar" : "c\303\241lculo"; int a2 = tw(q2, 10, 0); txd(ix + iw, yy, 18, q2, 10, encima(Z_CALC, 2) ? C_TXT : C_WIFI, 0); zona(ix + iw - a2 - 8, yy - 4, a2 + 16, 26, Z_CALC, 2); }   /* SOMA_1069_OBS_POSICION: los numeros, para quien los quiera */
        yy += 28;
    }
    int bajo = y + h - 18, hbot = 38, ay = bajo - hbot, preg = f->conectable && f->presente && !g_edit && !g_cal, anc = f->puede_ancla && !g_edit && !g_cal, extra = g_edit == 1 || g_cal ? 84 : (preg ? 44 : 0) + (anc ? 44 : 0), gh = h > 620 ? 118 : 96;
    if (g_calc_e && f->presente) {                                    /* SOMA_1069_OBS_POSICION: de donde sale esa distancia */
        char u[24]; int by = yy, bh = 150; caja(ix, by, iw, bh, 12, FF(0x000A1120)); int32_t sd = (int32_t)obs_pos_raiz((uint64_t)(f->var_q8 > 0 ? f->var_q8 : 0) * 256);
        uint32_t d = obs_distancia_mm(f->rssi_q8, f->p0_q8, g_s.n_q8), lo = obs_distancia_mm(f->rssi_q8 + g_s.sombra_q8 + sd, f->p0_q8, g_s.n_q8), hi = obs_distancia_mm(f->rssi_q8 - g_s.sombra_q8 - sd, f->p0_q8, g_s.n_q8);
        tx(ix + 12, by + 8, 20, "d = 1 m \303\227 10^((P0 \342\210\222 P) / (10 n))", 12, C_TXT, 1); int ry = by + 34;
        t[0] = 0; s_db(t, f->p0_q8, sizeof t); s_cat(t, f->calibrado == 1 ? " dBm, calibrado" : f->calibrado ? " dBm, del recorrido" : " dBm, lo habitual", sizeof t); ry = dato(ix + 12, ry, iw - 24, "P0, a 1 m", t) - 3;
        t[0] = 0; s_db(t, f->rssi_q8, sizeof t); s_cat(t, " dBm \302\261 ", sizeof t); u[0] = 0; obs_meta_num(u, sizeof u, (sd * 10 + 128) / 256, 1); s_cat(t, u, sizeof t); ry = dato(ix + 12, ry, iw - 24, "P, ahora", t) - 3;
        t[0] = 0; u[0] = 0; obs_meta_num(u, sizeof u, (g_s.n_q8 * 10 + 128) / 256, 1); s_cat(t, u, sizeof t); s_cat(t, g_s.entorno == 0 ? " (sin paredes)" : g_s.entorno == 1 ? " (una casa)" : " (paredes gruesas)", sizeof t); ry = dato(ix + 12, ry, iw - 24, "n", t) - 3;
        t[0] = 0; s_dist(t, d, sizeof t); ry = dato(ix + 12, ry, iw - 24, "\342\206\222 d", t) - 3;
        t[0] = 0; s_dist(t, lo, sizeof t); s_cat(t, " a ", sizeof t); s_dist(t, hi, sizeof t); s_cpy(u, "Paredes \302\261 ", sizeof u); s_num(u, (g_s.sombra_q8 + 128) / 256, sizeof u); s_cat(u, " dB", sizeof u); (void)dato(ix + 12, ry, iw - 24, u, t);
        yy += bh + 10;
    } else { grafica(ix, yy, iw, gh, f); yy += gh + 10; }
    if (f->ancla == 2 && yy + 62 < ay - extra - 8) { caja(ix, yy, iw, 58, 12, AL(0x1E, C_AMBAR)); parrafo(ix + 12, yy + 6, iw - 24, "No encaja con las dem\303\241s anclas: lo han movido o tiene algo delante. Ahora no se cuenta con \303\251l para situarte.", 11, 0x00FCD98A, 16); yy += 66; }
    int tope = ay - extra - 8, rot = f->dir == OBS_D_ROTATORIA && f->tipo != OBS_T_WIFI;
    if (rot) {
        if (yy + 62 < tope) { caja(ix, yy, iw, 58, 12, AL(0x1E, C_AMBAR)); parrafo(ix + 12, yy + 6, iw - 24, "No dice su nombre y cambia de direcci\303\263n cada pocos minutos para que no lo sigan: si le pones nombre, se perder\303\241.", 11, 0x00FCD98A, 16); yy += 66; }
    }
    #define CAB(n) (yy + 23 * (n) <= tope)
    if (CAB(1)) { t[0] = 0; s_num(t, f->rssi, sizeof t); s_cat(t, " dBm", sizeof t); int y1 = yy; yy = dato(ix, yy, iw, "Se\303\261al", t); barras(ix + iw - tw(t, 11, 0) - 28, y1 + 4, f->rssi, col); }
    if (CAB(1) && f->situado) {
        t[0] = 0; s_dist(t, (uint32_t)(f->x_mm < 0 ? -f->x_mm : f->x_mm), sizeof t); s_cat(t, f->x_mm < 0 ? " a la izq., " : " a la dcha., ", sizeof t);
        s_dist(t, (uint32_t)(f->y_mm < 0 ? -f->y_mm : f->y_mm), sizeof t); s_cat(t, f->y_mm < 0 ? " detr\303\241s" : " delante", sizeof t); yy = dato(ix, yy, iw, "Posici\303\263n", t);
    }
    if (CAB(1)) { if (f->rumbo >= 0) { static const char *const RB[8] = { "delante", "delante a la derecha", "a la derecha", "detr\303\241s a la derecha", "detr\303\241s", "detr\303\241s a la izquierda", "a la izquierda", "delante a la izquierda" }; yy = dato(ix, yy, iw, "Direcci\303\263n", RB[((f->rumbo + 22) / 45) & 7]); } else yy = dato(ix, yy, iw, "Direcci\303\263n", "sin medir"); }
    /* SOMA_1068_OBS_METADATOS: lo que dice de si mismo */
    if (f->hay_w && f->doble && yy + 46 < tope) { caja(ix, yy, iw, 42, 12, AL(0x1E, C_AMBAR)); parrafo(ix + 12, yy + 5, iw - 24, "Dos emisores distintos usan esta direcci\303\263n: un repetidor mal puesto o alguien que la imita.", 11, 0x00FCD98A, 16); yy += 50; }
    if (f->hay_b && (f->b.s_hay & ~(OBS_S_BAT | OBS_S_MV)) && yy + 58 < tope) {       /* un sensor: su medida, en grande */
        char u[80]; obs_bmeta_sensores(&f->b, u, sizeof u); caja(ix, yy, iw, 52, 12, FF(C_CARD2));
        tx(ix + 14, yy + 5, 18, "Publica sus medidas", 10, C_FAINT, 0); if (obs_sensor_de(f->b.s_de)[0]) txd(ix + iw - 14, yy + 5, 18, obs_sensor_de(f->b.s_de), 10, C_FAINT, 0);
        txr(ix + 14, yy + 23, 24, u, 14, C_CON, 1, iw - 28); yy += 60;
    }
    if (CAB(1) && f->situado && f->alto_ok) {                         /* SOMA_1070_OBS_ESFERA: a que altura esta respecto a la del equipo */
        int32_t za = f->alto_mm < 0 ? -f->alto_mm : f->alto_mm; t[0] = 0;
        if (za < 700) s_cat(t, "a tu altura", sizeof t);
        else { s_dist(t, (uint32_t)za, sizeof t); s_cat(t, f->alto_ok == 1 ? ", arriba o abajo" : f->alto_mm > 0 ? " por encima" : " por debajo", sizeof t); if (f->alto_ok == 2 && f->piso) { s_cat(t, " \302\267 ", sizeof t); if (f->piso == 1 || f->piso == -1) s_cat(t, f->piso > 0 ? "planta de arriba" : "planta de abajo", sizeof t); else { s_num(t, (uint32_t)(f->piso < 0 ? -f->piso : f->piso), sizeof t); s_cat(t, f->piso > 0 ? " plantas m\303\241s arriba" : " plantas m\303\241s abajo", sizeof t); } } }
        yy = dato(ix, yy, iw, "Altura", t);
    }
#ifdef OBS_CASA
    if (CAB(1) && f->hab >= 0 && f->hab < g_nh) yy = dato(ix, yy, iw, "Habitaci\303\263n", g_h[f->hab].nombre[0] ? g_h[f->hab].nombre : "Sin nombre");   /* SOMA_1071_OBS_PLANO */
#endif
    if (CAB(1) && f->tipo == OBS_T_WIFI) { t[0] = 0; s_num(t, f->canal, sizeof t); s_cat(t, f->mhz >= 4000 ? " (5 GHz)" : " (2,4 GHz)", sizeof t); if (f->hay_w && f->w.ancho > 20) { s_cat(t, " \302\267 ", sizeof t); s_num(t, f->w.ancho, sizeof t); s_cat(t, " MHz", sizeof t); } yy = dato(ix, yy, iw, "Canal", t); }
    if (CAB(1) && f->seg >= 0) yy = dato(ix, yy, iw, "Seguridad", wpa_sec_name(f->seg));
    if (f->hay_w) {
        const struct obs_wmeta *m = &f->w;
        if (CAB(1)) { t[0] = 0; if (m->gen) { s_cat(t, "Wi-Fi ", sizeof t); s_num(t, m->gen, sizeof t); } else s_cat(t, "Anterior a Wi-Fi 4", sizeof t); if (m->flujos) { s_cat(t, " \302\267 ", sizeof t); s_num(t, m->flujos, sizeof t); s_cat(t, m->flujos == 1 ? " flujo" : " flujos", sizeof t); } if (m->pais[0]) { s_cat(t, " \302\267 ", sizeof t); s_cat(t, m->pais, sizeof t); } yy = dato(ix, yy, iw, "Tipo", t); }
        if (CAB(1) && m->clientes != 0xFFFF) { t[0] = 0; s_num(t, m->clientes, sizeof t); s_cat(t, m->clientes == 1 ? " conectado" : " conectados", sizeof t); yy = dato(ix, yy, iw, "Clientes", t); }
        if (CAB(1) && m->hay_carga) { int q = m->ocup * 100 / 255, y1 = yy; t[0] = 0; s_num(t, q, sizeof t); s_cat(t, " % del tiempo", sizeof t); yy = dato(ix, yy, iw, "Canal ocupado", t); int bx = ix + iw - tw(t, 11, 0) - 62; caja(bx, y1 + 8, 50, 6, 3, FF(0x00223150)); if (q) caja(bx, y1 + 8, 50 * q / 100 < 6 ? 6 : 50 * q / 100, 6, 3, FF(q >= 60 ? C_AMBAR : C_CON)); }
        if (CAB(1) && f->encendido_s >= 60) { t[0] = 0; s_cat(t, "hace ", sizeof t); s_dura(t, (int64_t)f->encendido_s, sizeof t); if (f->reinicios) { s_cat(t, " \302\267 reiniciado ", sizeof t); if (f->reinicios > 1) { s_num(t, f->reinicios, sizeof t); s_cat(t, " veces", sizeof t); } else s_cat(t, "hace poco", sizeof t); } yy = dato(ix, yy, iw, "Encendido", t); }
        if (CAB(1) && (m->modelo[0] || m->fab[0])) { s_cpy(t, m->fab, sizeof t); if (m->fab[0] && m->modelo[0]) s_cat(t, " ", sizeof t); s_cat(t, m->modelo, sizeof t); yy = dato(ix, yy, iw, "Modelo", t); }
        if (CAB(1) && m->aparato[0]) yy = dato(ix, yy, iw, "Se llama", m->aparato);
    }
    if (f->hay_b) {
        const struct obs_bmeta *m = &f->b;
        if (CAB(1) && m->cat) yy = dato(ix, yy, iw, "Es", obs_cat_nombre(m->cat));
        if (CAB(1) && m->s_hay && !(m->s_hay & ~(OBS_S_BAT | OBS_S_MV))) { char u[40]; obs_bmeta_sensores(m, u, sizeof u); yy = dato(ix, yy, iw, "Su pila", u + 5); }   /* u = "pila 62 %" */
        if (CAB(1) && m->n_serv) { obs_bmeta_servicios(m, t, sizeof t); if (t[0]) yy = dato(ix, yy, iw, "Anuncia", t); }
        if (CAB(1) && m->fastpair) { static const char H[] = "0123456789ABCDEF"; for (int k = 0; k < 6; k++) t[k] = H[(m->fastpair >> (20 - 4 * k)) & 15]; t[6] = 0; yy = dato(ix, yy, iw, "Modelo (Fast Pair)", t); }
        if (CAB(1) && m->baliza == OBS_B_URL) yy = dato(ix, yy, iw, "Baliza con enlace", m->url);
        if (CAB(1) && m->baliza == OBS_B_IBEACON) { s_cpy(t, "grupo ", sizeof t); s_num(t, m->ib_mayor, sizeof t); s_cat(t, ", n\303\272mero ", sizeof t); s_num(t, m->ib_menor, sizeof t); yy = dato(ix, yy, iw, "iBeacon", t); }
        if (CAB(1) && m->banderas != 0xFF) yy = dato(ix, yy, iw, "Radio", m->banderas & 4 ? "solo Bluetooth LE" : "LE y cl\303\241sico");
        if (CAB(1) && m->ritmo_ms) { s_cpy(t, "cada ", sizeof t); if (m->ritmo_ms >= 1000) { char u[16]; u[0] = 0; obs_meta_num(u, sizeof u, (m->ritmo_ms + 50) / 100, 1); s_cat(t, u, sizeof t); s_cat(t, " s", sizeof t); } else { s_num(t, m->ritmo_ms, sizeof t); s_cat(t, " ms", sizeof t); } yy = dato(ix, yy, iw, "Se anuncia", t); }
    }
    if (CAB(1) && f->nredes > 1) { t[0] = 0; s_num(t, f->nredes, sizeof t); s_cat(t, " redes en el mismo aparato", sizeof t); yy = dato(ix, yy, iw, "Redes", t); }
    if (CAB(1) && f->conocido && f->nombre[0]) yy = dato(ix, yy, iw, "Se anuncia como", f->nombre);
    if (CAB(1) && f->preguntado == 2 && f->r_modelo[0]) yy = dato(ix, yy, iw, "Dice ser", f->r_modelo);
    if (CAB(1) && f->preguntado == 2 && f->r_fab[0]) yy = dato(ix, yy, iw, "De", f->r_fab);
    if (CAB(1) && f->dir == OBS_D_NOMBRE) yy = dato(ix, yy, iw, "Se le reconoce", "por su nombre");
    else if (CAB(1)) { static const char H[] = "0123456789ABCDEF"; for (int k = 0; k < 6; k++) { t[3 * k] = H[f->id[k] >> 4]; t[3 * k + 1] = H[f->id[k] & 15]; t[3 * k + 2] = k < 5 ? ':' : 0; } yy = dato(ix, yy, iw, "Identificador", t); }
    if (CAB(1)) { t[0] = 0; s_hace(t, now - f->primera_ms, sizeof t); yy = dato(ix, yy, iw, "Visto desde", t); }
    if (CAB(1) && f->hay_w && f->deriva_ok) { char u[16]; u[0] = 0; obs_meta_num(u, sizeof u, f->deriva_dppm < 0 ? -f->deriva_dppm : f->deriva_dppm, 1); s_cpy(t, f->deriva_dppm < 0 ? "\342\210\222" : "+", sizeof t); s_cat(t, u, sizeof t); s_cat(t, " ppm", sizeof t); yy = dato(ix, yy, iw, "Huella de su reloj", t); }
    #undef CAB
    if (g_edit == 1) {
        int ey = ay - 84; tx(ix, ey, 18, "\302\277C\303\263mo se llama?", 12, C_TXT, 1);
        tf_render(&g_tf, ix, ey + 24, iw, 40, 1, "Por ejemplo: M\303\263vil de Marcos", C_TXT); zona(ix, ey + 24, iw, 40, Z_CAMPO, 0);
        boton(ix, ay, (iw - 8) / 2, hbot, -1, "Cancelar", 0, Z_NOMBRE_NO, 0); boton(ix + (iw - 8) / 2 + 8, ay, (iw - 8) / 2, hbot, I_BIEN, "Guardar", 1, Z_NOMBRE_OK, 0);
    } else if (g_cal) {
        int ey = ay - 84, cw = (iw - 24) / 4; static const uint16_t MM[4] = { 500, 1000, 2000, 5000 }; tx(ix, ey, 18, "\302\277A qu\303\251 distancia est\303\241 de verdad?", 12, C_TXT, 1); tx(ix, ey + 18, 16, "Mejor sin nada en medio.", 11, C_DIM, 0);
        for (int k = 0; k < 4; k++) { t[0] = 0; s_dist(t, MM[k], sizeof t); boton(ix + k * (cw + 8), ey + 42, cw, 36, -1, t, 0, Z_CAL_MM, MM[k]); }
        boton(ix, ay, iw, hbot, -1, "Cancelar", 0, Z_CALIBRA, 0);
    } else {
        if (anc) {                                                    /* SOMA_1069_OBS_POSICION: un emisor situado puede servir de ancla; y se dice en que planta esta */
            int by = ay - 44 - (preg ? 44 : 0), mw = (iw - 8) / 2;
            boton(ix, by, mw, 36, f->ancla ? I_BIEN : -1, f->ancla ? "Es un ancla" : "Usar de ancla", f->ancla ? 0 : 1, Z_ANCLA, f->ancla ? 0 : 1);
            boton(ix + mw + 8, by, iw - mw - 8, 36, -1, f->ancla_planta > 0 ? "Planta de arriba" : f->ancla_planta < 0 ? "Planta de abajo" : "En esta planta", f->ancla ? 0 : -1, Z_ANCLA, 2);
        }
        if (preg) boton(ix, ay - 44, iw, 36, I_PREG, f->preguntado == 1 ? "Pregunt\303\241ndole\342\200\246" : f->preguntado == 2 ? "Preguntarle otra vez" : "Preguntarle qui\303\251n es", f->preguntado == 1 ? -1 : 0, Z_PREGUNTA, 0);
        boton(ix, ay, (iw - 8) * 56 / 100, hbot, I_LAPIZ, f->conocido ? "Cambiar nombre" : "Poner nombre", 1, Z_NOMBRE, 0);
        boton(ix + (iw - 8) * 56 / 100 + 8, ay, iw - 8 - (iw - 8) * 56 / 100, hbot, I_REGLA, "Calibrar", f->presente ? 0 : -1, Z_CALIBRA, 1);
    }
}
static int tarjeta_n(int x, int y, int w, int n, const char *s, uint32_t col) { char t[12]; t[0] = 0; s_num(t, n, sizeof t); caja(x, y, w, 66, 12, FF(C_CARD2)); txc(x, w, y + 8, 32, t, 24, col, 1); txc(x, w, y + 41, 16, s, 11, C_DIM, 0); return y; }
static void pinta_resumen(int x, int y, int w, int h)
{
    int ix = x + 18, iw = w - 36, yy = y + 16, tope = y + h - 14, cw = (iw - 16) / 3;
    tx(ix, yy, 22, g_s.on ? "A tu alrededor" : "En pausa", 15, C_TXT, 1);
    if (g_s.lugar >= 0) {                                        /* se parece a una escena guardada: probablemente se esta alli */
        static struct obs_ficha_esc e[OBS_NESC]; static uint32_t ver; if (ver != obs_srv_ver()) { ver = obs_srv_ver(); obs_srv_escenas(e); }
        char t[80], u[40]; corta(e[g_s.lugar].nombre[0] ? e[g_s.lugar].nombre : "un lugar", u, sizeof u, 11, 1, 96); s_cpy(t, "En ", sizeof t); s_cat(t, u, sizeof t);
        if (g_s.lugar_cambios) { s_cat(t, " \302\267 ", sizeof t); s_num(t, g_s.lugar_cambios, sizeof t); s_cat(t, g_s.lugar_cambios == 1 ? " cambio" : " cambios", sizeof t); }
        uint32_t col = g_s.lugar_cambios ? C_AMBAR : C_CON; int q = tw(t, 11, 1) + 20; caja(ix + iw - q, yy, q, 22, 11, AL(encima(Z_LUGAR, 0) ? 0x50 : 0x2A, col)); txc(ix + iw - q, q, yy, 22, t, 11, col, 1); zona(ix + iw - q, yy - 4, q, 30, Z_LUGAR, 0);
    }
    yy += 32;
    tarjeta_n(ix, yy, cw, (int)g_s.n_wifi, "Wi-Fi", C_WIFI); tarjeta_n(ix + cw + 8, yy, cw, (int)g_s.n_bt, "Bluetooth", C_BT); tarjeta_n(ix + 2 * cw + 16, yy, cw, (int)g_s.n_conocidos, "Con nombre", C_CON); yy += 80;
    /* las radios */
    caja(ix, yy, iw, 92, 12, FF(C_CARD2));
    int wf = g_s.wifi_hay && g_s.wifi_va; disco(ix + 18, yy + 24, 4, FF(wf ? C_CON : g_s.on ? C_ROJO : C_FAINT)); tx(ix + 32, yy + 6, 20, "Wi-Fi", 12, C_TXT, 1);
    txr(ix + 32, yy + 23, 18, g_s.demo ? "Demostraci\303\263n" : !g_s.on ? "En pausa" : g_s.wifi_porque[0] ? g_s.wifi_porque : g_s.asociada && !g_s.con_red ? "Solo oye tu router" : g_s.wifi_barre ? "Barriendo los canales" : "Escuchando", 11, C_DIM, 0, iw - 44);
    int bt = g_s.bt_va; disco(ix + 18, yy + 66, 4, FF(bt ? C_CON : g_s.on && g_s.bt_hay ? C_AMBAR : C_FAINT)); tx(ix + 32, yy + 48, 20, "Bluetooth", 12, C_TXT, 1);
    tx(ix + 32, yy + 65, 18, g_s.demo ? "Demostraci\303\263n" : !g_s.bt_hay ? "No hay adaptador" : !g_s.bt_encendido ? (g_s.bt_ocupado ? "Encendiendo\342\200\246" : "Apagado") : bt ? (g_s.nombres ? "Escuchando y preguntando nombres" : "Escuchando, sin preguntar a nadie") : g_s.on ? "Preparando\342\200\246" : "En pausa", 11, C_DIM, 0);
    if (g_s.bt_hay && !g_s.bt_encendido && !g_s.bt_ocupado && !g_s.demo) boton(ix + iw - 96, yy + 52, 84, 28, -1, "Encender", 1, Z_BT, 0);
    yy += 104;
    if (g_s.yo && yy + 74 <= tope) {                                  /* SOMA_1069_OBS_POSICION: donde esta el equipo */
        char t[110]; uint32_t col = g_s.yo == 2 ? C_CON : C_AMBAR; caja(ix, yy, iw, 64, 12, g_s.yo == 2 ? AL(0x1C, C_CON) : FF(C_CARD2));
        if (g_s.yo == 2) {
            if (g_s.sitio[0]) { s_cpy(t, "Est\303\241s en: ", sizeof t); s_cat(t, g_s.sitio, sizeof t); } else s_cpy(t, "Tu equipo est\303\241 situado", sizeof t);
#ifdef OBS_CASA
            if (!g_s.sitio[0] && g_s.yo_hab >= 0 && g_s.yo_hab < g_nh && g_h[g_s.yo_hab].nombre[0]) { s_cpy(t, "Est\303\241s en: ", sizeof t); s_cat(t, g_h[g_s.yo_hab].nombre, sizeof t); }   /* SOMA_1071_OBS_PLANO: por el plano */
#endif
            txr(ix + 14, yy + 7, 22, t, 12, C_TXT, 1, iw - 28);
            s_cpy(t, "\302\261 ", sizeof t); s_dist(t, g_s.yo_r68, sizeof t); s_cat(t, " \302\267 ", sizeof t); s_num(t, g_s.yo_oidas, sizeof t); s_cat(t, " anclas", sizeof t);
            if (g_s.yo_planta) s_cat(t, g_s.yo_planta == 1 ? " \302\267 planta de arriba" : g_s.yo_planta == -1 ? " \302\267 planta de abajo" : " \302\267 en otra planta", sizeof t);
            else if (g_s.yo_apartadas) { s_cat(t, " \302\267 ", sizeof t); s_num(t, g_s.yo_apartadas, sizeof t); s_cat(t, g_s.yo_apartadas == 1 ? " apartada" : " apartadas", sizeof t); }
        } else { tx(ix + 14, yy + 7, 22, "No s\303\251 d\303\263nde est\303\241s", 12, C_TXT, 1); s_cpy(t, "Se oyen ", sizeof t); s_num(t, g_s.yo_oidas, sizeof t); s_cat(t, " de ", sizeof t); s_num(t, g_s.yo_anclas, sizeof t); s_cat(t, " anclas (m\303\255n. 3)", sizeof t); }
        txr(ix + 14, yy + 31, 20, t, 11, col, 0, iw - 110);
        boton(ix + iw - 92, yy + 28, 80, 28, -1, "C\303\241lculos", 0, Z_CALC, 1); yy += 76;
    }
    if ((g_s.routers_carga || g_s.sensores) && yy + 40 <= tope) {      /* SOMA_1068_OBS_METADATOS: lo que dicen de si mismos */
        char t[96]; t[0] = 0;
        if (g_s.routers_carga) { s_num(t, g_s.clientes, sizeof t); s_cat(t, g_s.clientes == 1 ? " cliente en " : " clientes en ", sizeof t); s_num(t, g_s.routers_carga, sizeof t); s_cat(t, g_s.routers_carga == 1 ? " router" : " routers", sizeof t); }
        if (g_s.sensores) { if (t[0]) s_cat(t, " \302\267 ", sizeof t); s_num(t, g_s.sensores, sizeof t); s_cat(t, g_s.sensores == 1 ? " sensor" : " sensores", sizeof t); }
        caja(ix, yy, iw, 30, 12, FF(C_CARD2)); txr(ix + 14, yy, 30, t, 11, C_DIM, 0, iw - 28); yy += 42;
    }
    /* el movimiento */
    if (yy + 92 <= tope) {
        caja(ix, yy, iw, 92, 12, g_s.mov_activo ? AL(0x2A, C_AMBAR) : FF(C_CARD2)); tx(ix + 14, yy + 8, 20, "Movimiento cerca", 12, C_TXT, 1); txd(ix + iw - 14, yy + 8, 20, "experimental", 10, C_FAINT, 0);
        int bx = ix + 14, bw = iw - 28, nb = 24, gx = (bw + 3) / nb; int lleno = g_s.mov_listo ? g_s.mov_nivel * nb / 100 : g_s.asociada && g_s.on ? g_s.mov_aprende * nb / 100 : 0;
        for (int k = 0; k < nb; k++) caja(bx + k * gx, yy + 35, gx - 3, 14, 3, FF(k >= lleno ? 0x00223150 : !g_s.mov_listo ? C_FAINT : k < nb / 2 ? C_CON : C_AMBAR));
        const char *q = !g_s.on ? "En pausa" : !g_s.asociada ? "Con\303\251ctate a tu Wi-Fi para usarlo" : !g_s.mov_listo ? "Aprendiendo c\303\263mo es esto en calma\342\200\246" : g_s.mov_activo ? "Algo se mueve entre el router y t\303\272" : "Todo quieto";
        tx(ix + 14, yy + 60, 20, q, 11, g_s.mov_activo ? C_AMBAR : C_DIM, g_s.mov_activo); yy += 104;
    }
    if (yy + 138 <= tope) {
        caja(ix, yy, iw, 138, 12, FF(C_CARD2)); tx(ix + 14, yy + 8, 20, g_s.plano_de >= 0 ? "Plano del lugar puesto" : g_s.n_situados ? "Posiciones medidas" : g_s.hay_rumbos ? "Direcciones medidas" : "\302\277D\303\263nde est\303\241 cada cosa?", 12, C_TXT, 1);
        parrafo(ix + 14, yy + 30, iw - 28, g_s.hay_rumbos ? "El frente es hacia donde mirabas al empezar. Si cambias de sitio, m\303\255delo otra vez." : "Ahora solo se sabe la distancia. Gira sobre ti para saber la direcci\303\263n, o mide desde varios sitios para situarlo todo.", 11, C_DIM, 16);
        boton(ix + 14, yy + 92, (iw - 36) / 2, 34, I_GIRO, "Girar", g_s.on ? (g_s.hay_rumbos ? 0 : 1) : -1, Z_GIRO, 0);
        boton(ix + 22 + (iw - 36) / 2, yy + 92, (iw - 36) / 2, 34, I_RUTA, "Recorrer", g_s.on ? (g_s.n_situados ? 0 : 1) : -1, Z_REC, 0); yy += 150;
    }
    if (yy + 60 <= tope && !g_s.demo && !g_s.wifi_hay && !g_s.bt_hay) { boton(ix, yy, iw, 38, I_VAMOS, "Ver una demostraci\303\263n", 1, Z_OPCION, 4); yy += 50; }
    struct obs_linea l[8]; int cab = (tope - yy - 26) / 26; if (cab > 8) cab = 8;      /* lo ultimo que ha pasado, si queda sitio */
    if (cab >= 2) {
        static uint32_t ver; static int n, cb; if (ver != obs_srv_ver() || cb != cab) { ver = obs_srv_ver(); cb = cab; n = obs_srv_diario(l, 0, cab, 1, 0); }   /* no en cada cuadro: el diario puede ser largo */
        int hay = 0; for (int k = 0; k < n; k++) {
            if (!l[k].a.tipo) continue;
            if (!hay++) { tx(ix, yy, 20, "Lo \303\272ltimo", 12, C_TXT, 1); yy += 24; }
            struct cuando c = cuando(l[k].a.utc_seg); char t[90]; t[0] = 0; s_hora(t, &c, sizeof t); txd(ix + 38, yy, 24, t, 11, C_FAINT, 0);
            int sale = l[k].a.ev == OBS_EV_DESAPARECE, rei = l[k].a.ev == OBS_EV_REINICIO; simbolo(rei ? I_GIRO : sale ? I_SALE : I_ENTRA, ix + 54, yy + 12, 5, sale || rei ? C_AMBAR : C_CON);
            s_cpy(t, l[k].quien, sizeof t); s_cat(t, rei ? " se reinici\303\263" : sale ? " sali\303\263" : l[k].a.ev == OBS_EV_VUELVE ? " volvi\303\263" : " apareci\303\263", sizeof t); txr(ix + 68, yy, 24, t, 11, C_DIM, 0, iw - 68); yy += 26;
        }
    }
}

/* ---------------------------------------------------------------- las demas vistas */
#define FH 50
static void vacio(int x, int y, int w, int h, int sim, const char *a, const char *b) { disco(x + w / 2, y + h / 2 - 50, 34, FF(C_CARD2)); simbolo(sim, x + w / 2, y + h / 2 - 50, 15, C_FAINT); txc(x, w, y + h / 2 - 4, 24, a, 14, C_DIM, 1); txc(x, w, y + h / 2 + 20, 20, b, 12, C_FAINT, 0); }
static void barra_scroll(int x, int y, int h, int pos, int cab, int tot) { if (tot <= cab) return; int a = h * cab / tot; if (a < 30) a = 30; caja(x, y + (h - a) * pos / (tot - cab), 5, a, 2, FF(0x002F4167)); }
static void pinta_lista(int x, int y, int w, int h)
{
    int16_t *ix = g_t->O; int n = 0; for (int k = 0; k < g_nf; k++) if (cabeza(k)) ix[n++] = (int16_t)k;
    caja(x, y, w, h, 16, FF(C_CARD)); int cab = (h - 52) / FH;
    if (!n) { vacio(x, y, w, h, I_RADAR, g_s.on ? "Escuchando\342\200\246" : "En pausa", g_piso != 9 && g_s.pisos_ver ? "En el piso elegido no se oye nada." : "Aqu\303\255 saldr\303\241 cada emisor que se oiga."); aviso_piso(x + w - 12, y + h - 38); return; }
    if (g_lscroll > n - cab) g_lscroll = n - cab;
    if (g_lscroll < 0) g_lscroll = 0;
    int c1 = x + w - 300, c2 = x + w - 190, c3 = x + w - 26;
    tx(x + 70, y + 12, 20, "Emisor", 11, C_FAINT, 0); tx(c1, y + 12, 20, "Se\303\261al", 11, C_FAINT, 0); tx(c2, y + 12, 20, "Distancia", 11, C_FAINT, 0); txd(c3, y + 12, 20, "Visto", 11, C_FAINT, 0);
    uint64_t now = timer_get_uptime_ms();
    for (int q = 0; q < cab && q + g_lscroll < n; q++) {
        const struct obs_fila *f = &g_f[ix[q + g_lscroll]]; int yy = y + 40 + q * FH, sel = f->i == g_sel; uint32_t col = color_de(f); char t[100];
        if (sel || encima(Z_EMISOR, f->i)) caja(x + 10, yy, w - 26, FH - 4, 12, FF(sel ? 0x001C2A47 : 0x00142038));
        disco(x + 38, yy + 23, 17, AL(f->presente ? 0x30 : 0x14, col)); icono(icono_de(f), x + 38, yy + 23, 9, f->presente ? col : C_FAINT);
        txr(x + 68, yy + 5, 20, f->titulo, 13, f->presente ? C_TXT : C_DIM, f->conocido, c1 - x - 84);
        s_cpy(t, obs_clase_nombre(f->clase), sizeof t); if (f->marca[0]) { s_cat(t, " \302\267 ", sizeof t); s_cat(t, f->marca, sizeof t); } if (f->nredes > 1) { s_cat(t, " \302\267 ", sizeof t); s_num(t, f->nredes, sizeof t); s_cat(t, " redes", sizeof t); }
        if (f->hay_w && f->w.clientes != 0xFFFF) { s_cat(t, " \302\267 ", sizeof t); s_num(t, f->w.clientes, sizeof t); s_cat(t, f->w.clientes == 1 ? " cliente" : " clientes", sizeof t); }   /* SOMA_1068_OBS_METADATOS */
        if (f->hay_b && f->b.s_hay) { char u[80]; if (obs_bmeta_sensores(&f->b, u, sizeof u)) { s_cat(t, " \302\267 ", sizeof t); s_cat(t, u, sizeof t); } }
        txr(x + 68, yy + 24, 18, t, 11, C_FAINT, 0, c1 - x - 84);
        if (f->presente) {
            barras(c1, yy + 15, f->rssi, col); t[0] = 0; s_num(t, f->rssi, sizeof t); tx(c1 + 28, yy + 12, 22, t, 12, C_DIM, 0);
            t[0] = 0; s_dist(t, f->dist_mm, sizeof t); tx(c2, yy + 12, 22, t, 13, C_TXT, 1); if (f->tend) simbolo(f->tend == OBS_TEND_CERCA ? I_CERCA : I_LEJOS, c2 + 64, yy + 23, 6, f->tend == OBS_TEND_CERCA ? C_CON : C_AMBAR);
        } else tx(c1, yy + 12, 22, "Fuera de la zona", 12, C_AMBAR, 0);
        t[0] = 0; s_hace(t, now - f->ultima_ms, sizeof t); txd(c3, yy + 12, 22, now - f->ultima_ms < 15000 ? "ahora" : t, 11, C_DIM, 0);
        zona(x + 10, yy, w - 26, FH - 4, Z_EMISOR, f->i);
    }
    barra_scroll(x + w - 11, y + 40, h - 56, g_lscroll, cab, n);
    aviso_piso(x + w - 22, y + h - 38);
}
static void pinta_canales(int x, int y, int w, int h)
{
    static const uint32_t PAL[] = { 0x0038BDF8, 0x00A78BFA, 0x0034D399, 0x00FBBF24, 0x00F472B6, 0x00FB923C, 0x0022D3EE, 0x00A3E635 };
    int h1 = (h - 14) * 58 / 100, h2 = h - 14 - h1; caja(x, y, w, h1, 16, FF(C_CARD)); caja(x, y + h1 + 14, w, h2, 16, FF(C_CARD));
    tx(x + 22, y + 14, 24, "2,4 GHz", 16, C_TXT, 1); char t[80];
    if (g_s.n_wifi) { t[0] = 0; s_cat(t, "El m\303\241s libre: canal ", sizeof t); s_num(t, g_s.mejor24, sizeof t); int q = tw(t, 12, 1) + 28; caja(x + w - q - 18, y + 14, q, 26, 13, AL(0x2C, C_CON)); txc(x + w - q - 18, q, y + 14, 26, t, 12, C_CON, 1); }
    int gx = x + 50, gw = w - 80, gy = y + 60, gh = h1 - 100, paso = gw / 16, base = gy + gh;
    for (int v = -90; v <= -30; v += 20) { int yy = base - (v + 95) * gh / 70; fb_fill_rect((uint32_t)gx, (uint32_t)yy, (uint32_t)gw, 1, 0x00182338); t[0] = 0; s_num(t, v, sizeof t); txd(gx - 8, yy - 8, 16, t, 10, C_FAINT, 0); }
    struct rec R[40]; int nr = 0;
    for (int c = 1; c <= 13; c++) { t[0] = 0; s_num(t, c, sizeof t); txc(gx + (c + 1) * paso - 15, 30, base + 6, 18, t, 11, c == g_s.mejor24 && g_s.n_wifi ? C_CON : C_DIM, c == g_s.mejor24 && g_s.n_wifi); }
    { int hay = 0;                                                 /* SOMA_1068_OBS_METADATOS: lo ocupado que dicen ver el canal los routers que estan en el */
      for (int c = 1; c <= 13; c++) if (g_s.dicho24[c] >= 0) { int q = g_s.dicho24[c], cx = gx + (c + 1) * paso; hay = 1; caja(cx - 13, base + 26, 26, 4, 2, FF(0x00223150)); if (q) caja(cx - 13, base + 26, 26 * q / 100 < 4 ? 4 : 26 * q / 100, 4, 2, FF(q >= 60 ? C_AMBAR : C_CON)); }
      if (hay) txd(x + w - 18, y + 44, 14, "Barra bajo el canal: lo ocupado que dice verlo su router", 9, C_FAINT, 0); }
    for (int k = g_nf - 1; k >= 0; k--) {                        /* cada red ocupa cuatro canales: una loma tan alta como su senal */
        const struct obs_fila *f = &g_f[k]; if (f->tipo != OBS_T_WIFI || !f->presente || f->canal < 1 || f->canal > 13) continue;
        uint32_t col = PAL[f->i & 7]; int alto = (f->rssi + 95) * gh / 70; if (alto < 6) alto = 6; if (alto > gh) alto = gh;
        int c = gx + (f->canal + 1) * paso, m = 2 * paso, ax = 0, ay = 0, on = f->i == g_sel || encima(Z_EMISOR, f->i);
        for (int q = -m; q <= m; q++) { int e = (int)((int64_t)q * q * 1000 / ((int64_t)m * m)); int yy = alto * (1000 - e * e / 1000) / 1000; fb_fill_rect_alpha(c + q, base - yy, 1, yy, AL(on ? 0x55 : 0x20, col)); if (q > -m) lin(ax, ay, (c + q) * 16, (base - yy) * 16, on ? 44 : 26, FF(col)); ax = (c + q) * 16; ay = (base - yy) * 16; }
        zona(c - m / 2, base - alto, m, alto, Z_EMISOR, f->i);
    }
    for (int k = 0; k < g_nf && nr < 40; k++) {
        const struct obs_fila *f = &g_f[k]; if (f->tipo != OBS_T_WIFI || !f->presente || f->canal < 1 || f->canal > 13) continue;
        int alto = (f->rssi + 95) * gh / 70; if (alto < 6) alto = 6; if (alto > gh) alto = gh;
        char u[48]; int a = corta(f->titulo, u, sizeof u, 11, 1, 130), c = gx + (f->canal + 1) * paso, lx = c - a / 2, ly = base - alto - 20;
        for (int q = 0; q < 3 && !libre(R, nr, lx - 4, ly, a + 8, 17); q++) ly -= 18;
        if (ly < y + 44 || !libre(R, nr, lx - 4, ly, a + 8, 17)) continue;
        R[nr++] = (struct rec){ lx - 4, ly, a + 8, 17 }; tx(lx, ly, 17, u, 11, PAL[f->i & 7], 1);
    }
    int y2 = y + h1 + 14; tx(x + 22, y2 + 12, 24, "5 GHz", 16, C_TXT, 1);
    static const uint8_t C5[] = { 36, 40, 44, 48, 52, 56, 60, 64, 100, 104, 108, 112, 116, 120, 124, 128, 132, 136, 140, 144, 149, 153, 157, 161, 165 };
    int n5 = (int)sizeof C5, p5 = gw / n5, b2 = y2 + h2 - 34, g2 = h2 - 84; fb_fill_rect((uint32_t)gx, (uint32_t)b2, (uint32_t)gw, 1, 0x00223150);
    for (int q = 0; q < n5; q++) {
        int cx = gx + q * p5 + p5 / 2, num = 0; const struct obs_fila *m = 0;
        for (int k = 0; k < g_nf; k++) if (g_f[k].tipo == OBS_T_WIFI && g_f[k].presente && g_f[k].canal == C5[q]) { num++; if (!m || g_f[k].rssi > m->rssi) m = &g_f[k]; }
        t[0] = 0; s_num(t, C5[q], sizeof t); txc(cx - 16, 32, b2 + 6, 16, t, 10, m ? C_TXT : C_FAINT, m != 0);
        caja(cx - p5 / 4, b2 - g2, p5 / 2, g2, p5 / 4 < 6 ? p5 / 4 : 6, FF(0x00111B2F)); if (!m) continue;
        int alto = (m->rssi + 95) * g2 / 70; if (alto < 8) alto = 8; if (alto > g2) alto = g2;
        caja(cx - p5 / 4, b2 - alto, p5 / 2, alto, p5 / 4 < 6 ? p5 / 4 : 6, FF(PAL[m->i & 7])); zona(cx - p5 / 2, b2 - g2, p5, g2, Z_EMISOR, m->i);
        if (num > 1) { t[0] = 0; s_num(t, num, sizeof t); txc(cx - 16, 32, b2 - alto - 18, 16, t, 11, C_TXT, 1); }
        if (m->i == g_sel || encima(Z_EMISOR, m->i)) { char u[48]; int a = corta(m->titulo, u, sizeof u, 11, 1, 160), lx = cx - a / 2; if (lx + a > x + w - 14) lx = x + w - 14 - a; caja(lx - 8, y2 + 30, a + 16, 20, 10, FF(C_CARD2)); tx(lx, y2 + 30, 20, u, 11, C_TXT, 1); }
    }
}
#define DH 46
static void pinta_diario(int x, int y, int w, int h)
{
    struct obs_linea *l = g_t->l; caja(x, y, w, h, 16, FF(C_CARD));
    int fx = x + 18; fx += ficha_chip(fx, y + 14, "Con nombre", g_dcon, C_CON, Z_DI_CON, 1) + 6; ficha_chip(fx, y + 14, "Todos", !g_dcon, C_WIFI, Z_DI_CON, 0);
    if (!g_s.demo) { if (g_dborra) boton(x + w - 200, y + 11, 182, 32, I_BASURA, "S\303\255, borrarlo todo", 2, Z_DI_BORRA_SI, 0); else boton(x + w - 118, y + 11, 100, 32, I_BASURA, "Borrar", 0, Z_DI_BORRA, 0); }
    int cab = (h - 72) / DH; if (cab > 31) cab = 31;
    int n = obs_srv_diario(l, g_dscroll, cab + 1, g_dcon, &g_total_d);
    if (!n) { vacio(x, y, w, h, I_DIARIO, "Todav\303\255a no ha pasado nada", "Aqu\303\255 queda apuntado qui\303\251n llega, qui\303\251n se va y a qu\303\251 hora."); return; }
    int64_t dia = -1;
    for (int k = 0; k < n && k < cab; k++) {
        int yy = y + 56 + k * DH; struct cuando c = cuando(l[k].a.utc_seg); char t[120];
        if (c.dia != dia) { t[0] = 0; s_dia(t, &c, sizeof t); tx(x + 22, yy, DH, t, 12, C_TXT, 1); dia = c.dia; }
        t[0] = 0; s_hora(t, &c, sizeof t); txd(x + 160, yy, DH, t, 13, C_DIM, 0);
        int cx = x + 188; if (k + 1 < n && k + 1 < cab) fb_fill_rect((uint32_t)cx, (uint32_t)(yy + 23), 2, DH, 0x00223150);
        if (!l[k].a.tipo) { disco(cx + 1, yy + 23, 5, FF(C_FAINT)); tx(cx + 26, yy, DH, l[k].a.ev == OBS_EV_EMPIEZA ? "El Observatorio empieza a escuchar" : "El Observatorio deja de escuchar", 12, C_FAINT, 0); continue; }
        uint8_t ev = l[k].a.ev; uint32_t col = ev == OBS_EV_DESAPARECE || ev == OBS_EV_REINICIO || ev == OBS_EV_MOVIMIENTO ? C_AMBAR : C_CON; disco(cx + 1, yy + 23, 14, FF(C_CARD)); disco(cx + 1, yy + 23, 13, AL(0x34, col)); simbolo(ev == OBS_EV_REINICIO ? I_GIRO : ev == OBS_EV_DESAPARECE ? I_SALE : I_ENTRA, cx + 1, yy + 23, 6, col);
        uint32_t tc = l[k].a.tipo == OBS_T_WIFI ? C_WIFI : C_BT; icono(l[k].clase, cx + 38, yy + 23, 8, tc);
        char u[64]; int a = corta(l[k].quien, u, sizeof u, 13, l[k].conocido, w - 460); tx(cx + 58, yy, DH, u, 13, C_TXT, l[k].conocido);
        t[0] = 0; s_cat(t, ev == OBS_EV_MOVIMIENTO ? "algo se movi\303\263 entre \303\251l y el equipo" : ev == OBS_EV_REINICIO ? "se reinici\303\263 (su reloj volvi\303\263 a empezar)" : ev == OBS_EV_DESAPARECE ? "sali\303\263 de la zona" : ev == OBS_EV_VUELVE ? "volvi\303\263" : "apareci\303\263", sizeof t);
        if (ev == OBS_EV_VUELVE && l[k].fuera_seg >= 0) { s_cat(t, ", tras ", sizeof t); s_dura(t, l[k].fuera_seg, sizeof t); s_cat(t, " fuera", sizeof t); }
        tx(cx + 66 + a, yy, DH, t, 13, C_DIM, 0);
    }
    barra_scroll(x + w - 11, y + 56, h - 72, g_dscroll, cab, g_total_d);
}
static void pinta_escenas(int x, int y, int w, int h)
{
    struct obs_ficha_esc e[OBS_NESC]; int n = obs_srv_escenas(e), lw = 330, dx = x + lw + 14, dw = w - lw - 14; char t[120];
    caja(x, y, lw, h, 16, FF(C_CARD)); caja(dx, y, dw, h, 16, FF(C_CARD));
    if (g_esc >= 0 && (g_esc >= OBS_NESC || !e[g_esc].hay)) g_esc = -1;
    int yy = y + 16;
    if (g_edit == 2) {
        tx(x + 18, yy, 20, "\302\277C\303\263mo se llama este lugar?", 12, C_TXT, 1); tf_render(&g_tf, x + 18, yy + 26, lw - 36, 40, 1, "Por ejemplo: Sal\303\263n", C_TXT); zona(x + 18, yy + 26, lw - 36, 40, Z_CAMPO, 0);
        boton(x + 18, yy + 76, (lw - 44) / 2, 36, -1, "Cancelar", 0, Z_NOMBRE_NO, 0); boton(x + 26 + (lw - 44) / 2, yy + 76, (lw - 44) / 2, 36, I_BIEN, "Guardar", 1, Z_NOMBRE_OK, 0); yy += 128;
    } else { boton(x + 18, yy, lw - 36, 40, I_ESCENAS, n >= OBS_NESC ? "No caben m\303\241s: borra alguno" : "Guardar este lugar", g_s.on && n < OBS_NESC ? 1 : -1, Z_ESC_NUEVA, 0); yy += 56; }
    for (int k = 0; k < OBS_NESC; k++) {
        if (!e[k].hay || yy + 60 > y + h - 8) continue;
        int sel = k == g_esc; if (sel || encima(Z_ESC, k)) caja(x + 10, yy, lw - 20, 60, 12, FF(sel ? 0x001C2A47 : 0x00142038));
        txr(x + 24, yy + 9, 22, e[k].nombre[0] ? e[k].nombre : "Sin nombre", 13, C_TXT, 1, lw - 110); struct cuando c = cuando(e[k].utc_seg);
        t[0] = 0; s_dia(t, &c, sizeof t); s_cat(t, " a las ", sizeof t); s_hora(t, &c, sizeof t); s_cat(t, " \302\267 ", sizeof t); s_num(t, e[k].n, sizeof t); s_cat(t, e[k].situados ? " emisores \302\267 con plano" : " emisores", sizeof t); txr(x + 24, yy + 32, 18, t, 11, C_DIM, 0, lw - 110);
        if (e[k].parecido >= 0) { int p = e[k].parecido; uint32_t col = p >= 80 ? C_CON : p >= 50 ? C_AMBAR : C_ROJO; arco((x + lw - 44) * 16, (yy + 30) * 16, 19 * 16, 0, 360, 56, FF(0x001F2C48)); if (p) arco((x + lw - 44) * 16, (yy + 30) * 16, 19 * 16, 0, 360 * p / 100, 56, FF(col)); t[0] = 0; s_num(t, p, sizeof t); txc(x + lw - 64, 40, yy + 20, 20, t, 12, C_TXT, 1); }
        zona(x + 10, yy, lw - 20, 60, Z_ESC, k); yy += 66;
    }
    if (g_esc < 0) { vacio(dx, y, dw, h, I_ESCENAS, n ? "Elige un lugar para compararlo" : "Guarda este lugar para que lo conozca", n ? "Ver\303\241s qu\303\251 se sale de lo normal all\303\255." : "Aprender\303\241 qu\303\251 es lo normal aqu\303\255 y avisar\303\241 de lo que falte, sobre o se mueva."); return; }
    txr(dx + 22, y + 16, 26, e[g_esc].nombre[0] ? e[g_esc].nombre : "Sin nombre", 17, C_TXT, 1, dw - 160); boton(dx + dw - 118, y + 13, 100, 32, I_BASURA, "Borrar", 0, Z_ESC_BORRA, g_esc);
    if (e[g_esc].parecido < 0) { vacio(dx, y, dw, h, I_RADAR, g_s.on ? "Escuchando un poco antes de comparar\342\200\246" : "En pausa", g_s.on ? "Unos segundos m\303\241s." : "Pulsa Escuchar para comparar."); return; }
    struct obs_dif *d = g_t->d; int nd = obs_srv_escena_dif(g_esc, d, 40); t[0] = 0; s_cat(t, "Ahora se parece un ", sizeof t); s_num(t, e[g_esc].parecido, sizeof t); s_cat(t, " % \302\267 aprendido en ", sizeof t); s_num(t, e[g_esc].visitas, sizeof t); s_cat(t, e[g_esc].visitas == 1 ? " visita" : " visitas", sizeof t); tx(dx + 22, y + 44, 20, t, 12, C_DIM, 0);
    int pl = 0;                                                  /* el plano guardado: donde suele estar cada cosa */
    if (e[g_esc].situados && dw > 620 && h > 330) {
        struct obs_pt *pt = g_t->pt; int np = obs_srv_escena_puntos(g_esc, pt, 24), g = h - 200 < 330 ? h - 200 : 330, gx, gy = y + 80; int32_t lim = 3000; if (g > dw / 2) g = dw / 2; gx = dx + dw - g - 20; pl = g + 26;
        struct rec R[52]; int nr = 0; R[nr++] = (struct rec){ gx + g / 2 - 10, gy + g / 2 - 10, 20, 20 };
        for (int k = 0; k < np; k++) { int32_t a = pt[k].x_mm < 0 ? -pt[k].x_mm : pt[k].x_mm, b = pt[k].y_mm < 0 ? -pt[k].y_mm : pt[k].y_mm; if (a + 1000 > lim) lim = a + 1000; if (b + 1000 > lim) lim = b + 1000; }
        caja(gx, gy, g, g, 14, FF(0x000B1424));
        for (int32_t m = 1000; m <= lim; m += lim > 12000 ? 5000 : lim > 6000 ? 2000 : 1000) arco((gx + g / 2) * 16, (gy + g / 2) * 16, (int)((int64_t)m * (g / 2 - 14) / lim) * 16, 0, 360, 16, FF(0x001B2A45));
        for (int k = 0; k < np; k++) { int px = gx + g / 2 + (int)((int64_t)pt[k].x_mm * (g / 2 - 14) / lim), py = gy + g / 2 - (int)((int64_t)pt[k].y_mm * (g / 2 - 14) / lim); uint32_t col = pt[k].tipo == OBS_T_WIFI ? C_WIFI : C_BT;
            disco(px, py, 11, AL(0x40, col)); icono(pt[k].oc, px, py, 6, col); R[nr++] = (struct rec){ px - 11, py - 11, 22, 22 }; }
        for (int k = 0; k < np; k++) {                         /* los nombres que quepan sin pisarse */
            int px = gx + g / 2 + (int)((int64_t)pt[k].x_mm * (g / 2 - 14) / lim), py = gy + g / 2 - (int)((int64_t)pt[k].y_mm * (g / 2 - 14) / lim); char u[24]; int a = corta(pt[k].quien, u, sizeof u, 10, 0, 96);
            int sx[3] = { px - a / 2, px + 14, px - 14 - a }, sy[3] = { py + 12, py - 7, py - 7 };
            for (int q = 0; q < 3; q++) if (sx[q] >= gx + 4 && sx[q] + a <= gx + g - 4 && sy[q] + 14 <= gy + g - 2 && libre(R, nr, sx[q], sy[q], a, 14)) { tx(sx[q], sy[q], 14, u, 10, C_DIM, 0); R[nr++] = (struct rec){ sx[q], sy[q], a, 14 }; break; }
        }
        disco(gx + g / 2, gy + g / 2, 8, FF(0x000B1424)); icono(OC_PC, gx + g / 2, gy + g / 2, 5, C_CON);
        tx(gx + 8, gy + 4, 18, "Su plano", 10, C_FAINT, 0);
        boton(gx, gy + g + 10, g, 34, I_RUTA, g_s.plano_de == g_esc ? "Plano puesto en el radar" : "Poner este plano en el radar", g_s.on && g_s.plano_de != g_esc ? 0 : -1, Z_ESC_PLANO, g_esc);
        parrafo(gx, gy + g + 52, g, "Vale con el port\303\241til donde estaba y mirando al mismo lado.", 10, C_FAINT, 15);
    }
    dw -= pl;
    if (!nd) { vacio(dx, y, dw, h, I_BIEN, "Todo como de costumbre", "No falta nada de lo habitual ni hay nada nuevo."); return; }
    yy = y + 80;
    for (int k = 0; k < nd && yy + 44 <= y + h - 10; k++, yy += 46) {
        static const char *const Q[] = { "", "Es nuevo", "Falta", "M\303\241s cerca de lo normal", "M\303\241s lejos de lo normal" }; int c = d[k].clase; uint32_t col = c == OBS_C_NUEVO ? C_WIFI : c == OBS_C_FALTA ? C_ROJO : c == OBS_C_CERCA ? C_CON : C_AMBAR;
        disco(dx + 40, yy + 22, 15, AL(0x30, col)); icono(d[k].oc, dx + 40, yy + 22, 8, col); txr(dx + 68, yy, 44, d[k].quien, 13, C_TXT, 0, dw - 290);
        int q = tw(Q[c], 11, 1) + 24; caja(dx + dw - 22 - q, yy + 10, q, 24, 12, AL(0x26, col)); txc(dx + dw - 22 - q, q, yy + 10, 24, Q[c], 11, col, 1);
    }
}
static int opcion(int x, int y, int w, const char *a, const char *b, int on, int id) { tx(x + 22, y + 10, 22, a, 13, C_TXT, 1); parrafo(x + 22, y + 32, w - 120, b, 11, C_DIM, 16); interruptor(x + w - 66, y + 20, on, Z_OPCION, id); fb_fill_rect((uint32_t)(x + 22), (uint32_t)(y + 71), (uint32_t)(w - 44), 1, C_LINE); return y + 72; }
/* SOMA_1070_OBS_ESFERA: cuantos pisos hay encima y debajo y cuanto mide cada uno */
static int cuenta(int x, int y, const char *q, const char *v, int id)
{
    tx(x, y, 16, q, 10, C_FAINT, 0);
    for (int k = 0; k < 2; k++) { int bx = x + k * 74, en = encima(Z_PISOS, id + k); caja(bx, y + 18, 26, 26, 9, FF(en ? 0x00243352 : 0x001A2741)); borde(bx, y + 18, 26, 26, 9, FF(0x002B3C5E)); L(bx + 8, y + 31, bx + 18, y + 31, 24, FF(0x00FFFFFF)); if (k) L(bx + 13, y + 26, bx + 13, y + 36, 24, FF(0x00FFFFFF)); zona(bx, y + 18, 26, 26, Z_PISOS, id + k); }
    txc(x + 26, 48, y + 18, 26, v, 12, C_TXT, 1);
    return x + 118;
}
static int opcion_pisos(int x, int y, int w)
{
    char t[16]; int xx = x + 22;
    tx(x + 22, y + 10, 22, "Los pisos del edificio", 13, C_TXT, 1); interruptor(x + w - 66, y + 20, g_s.pisos_ver, Z_VISTA3D, 5);
    parrafo(x + 22, y + 32, w - 120, "Di cu\303\241ntos hay encima y debajo del tuyo y cu\303\241nto mide cada uno: la esfera los dibuja.", 11, C_DIM, 16);
    t[0] = 0; s_num(t, (uint32_t)g_s.pisos_arriba, sizeof t); xx = cuenta(xx, y + 70, "Encima", t, 0);
    t[0] = 0; s_num(t, (uint32_t)g_s.pisos_abajo, sizeof t); xx = cuenta(xx, y + 70, "Debajo", t, 2);
    t[0] = 0; s_num(t, (uint32_t)(g_s.alto_planta_mm / 1000), sizeof t); s_cat(t, ",", sizeof t); s_num(t, (uint32_t)(g_s.alto_planta_mm / 100 % 10), sizeof t); s_cat(t, " m", sizeof t); cuenta(xx, y + 70, "De suelo a suelo", t, 4);
    fb_fill_rect((uint32_t)(x + 22), (uint32_t)(y + 125), (uint32_t)(w - 44), 1, C_LINE);
    return y + 126;
}
static void pinta_opc(int x, int y, int w, int h)
{
    int dos = w >= 880, cw = dos ? (w > 1080 ? 1080 : w) : w > 760 ? 760 : w, cx = x + (w - cw) / 2, yy = y + 8; caja(cx, y, cw, h < 640 ? h : 640, 16, FF(C_CARD));
    if (dos) {                                                       /* SOMA_1069_OBS_POSICION: lo de situarse, en una segunda columna */
        int c2 = cx + cw / 2, y2 = y + 8; fb_fill_rect((uint32_t)c2, (uint32_t)(y + 20), 1, (uint32_t)((h < 640 ? h : 640) - 40), C_LINE);
        y2 = opcion(c2, y2, cw / 2, "Situar el equipo con los routers", "Con los routers ya situados, dice d\303\263nde est\303\241s y va situando lo dem\303\241s al moverte. Solo escucha.", g_s.situarme, 6);
        y2 = opcion(c2, y2, cw / 2, "Tener en cuenta las plantas", "Mira tambi\303\251n si est\303\241s en la planta de arriba o en la de abajo.", g_s.plantas, 7);
        y2 = opcion_pisos(c2, y2, cw / 2);
#ifdef OBS_CASA
        {   /* SOMA_1076_OBS_GRABADORA: grabar lo que se oye, y la comprobacion del equipo */
            char d[200], b[64]; d[0] = 0; b[0] = 0;
            if (g_s.graba) { s_cat(d, "Grabando: ", sizeof d); s_num(d, g_s.graba_seg, sizeof d); s_cat(d, " s, ", sizeof d); s_num(d, g_s.graba_kb, sizeof d); s_cat(d, " KB. Al parar se guarda en " OBS_F_GRABA, sizeof d); }
            else s_cat(d, "Apunta cada medida para repetirla despu\303\251s. Sin nombres ni direcciones: cada emisor es un n\303\272mero. Queda en " OBS_F_GRABA, sizeof d);
            y2 = opcion(c2, y2, cw / 2, "Grabar lo que se oye", d, g_s.graba, 9);
            if (g_s.chk) { s_cat(b, "Comprobando\342\200\246 ", sizeof b); s_num(b, g_s.chk_seg, sizeof b); s_cat(b, " s de 60", sizeof b); } else s_cat(b, "Comprobar este equipo (1 minuto)", sizeof b);
            boton(c2 + 22, y2 + 8, cw / 2 - 44, 34, -1, b, g_s.chk || !g_s.on ? -1 : 0, Z_OPCION, 10); y2 += 50;
        }
#endif
        y2 = opcion(c2, y2, cw / 2, "Poder situar en el mapa", "Solo cuando lo pidas, pregunta a un servicio de internet d\303\263nde est\303\241n las redes que se oyen. Se le env\303\255an sus identificadores.", g_s.mapa, 8);
        parrafo(c2 + 22, y2 + 12, cw / 2 - 44, "La posici\303\263n sale de lo fuerte que se oye cada router. Con paredes de por medio el margen es de metros, y el programa lo dice. En la vista del radar, el bot\303\263n C\303\241lculos ense\303\261a los n\303\272meros.", 11, C_FAINT, 16);
        cw /= 2;
    }
    yy = opcion(cx, yy, cw, "Barrer todos los canales con la Wi-Fi conectada", "Oye a todos los routers y no solo al tuyo. Mientras tanto, Internet puede ir un poco m\303\241s lento.", g_s.con_red, 1);
    yy = opcion(cx, yy, cw, "Seguir escuchando al cerrar la ventana", "El diario se sigue escribiendo aunque no lo est\303\251s mirando.", g_s.fondo, 2);
    yy = opcion(cx, yy, cw, "Avisarme de los que tienen nombre", "Un aviso en pantalla cuando llegan, se van o vuelven.", g_s.avisar, 3);
    yy = opcion(cx, yy, cw, "Preguntar su nombre a los Bluetooth", "Muchos solo lo dicen si se les pregunta. Es una pregunta normal, pero entonces el equipo emite: deja de ser solo oyente.", g_s.nombres, 5);
    yy = opcion(cx, yy, cw, "Demostraci\303\263n", "Una casa inventada para ver c\303\263mo funciona. No usa la radio ni guarda nada.", g_s.demo, 4);
    if (!dos && h >= 620 + 72) yy = opcion(cx, yy, cw, "Situar el equipo con los routers", "Dice d\303\263nde est\303\241s con los routers ya situados. Solo escucha.", g_s.situarme, 6);
    tx(cx + 22, yy + 12, 22, "\302\277C\303\263mo es el sitio?", 13, C_TXT, 1); tx(cx + 22, yy + 34, 18, "Afina las distancias: las paredes se comen la se\303\261al.", 11, C_DIM, 0);
    int fx = cx + 22; static const char *const E[3] = { "Abierto, sin paredes", "Una casa normal", "Paredes gruesas" }; for (int k = 0; k < 3; k++) fx += ficha_chip(fx, yy + 60, E[k], g_s.entorno == k, C_WIFI, Z_ENTORNO, k) + 8;
    fb_fill_rect((uint32_t)(cx + 22), (uint32_t)(yy + 100), (uint32_t)(cw - 44), 1, C_LINE);
    parrafo(cx + 22, yy + 112, cw - 44, g_s.nombres ? "El Observatorio no se conecta a nadie ni lee lo que se transmite; ahora, adem\303\241s de escuchar, pregunta su nombre a los Bluetooth. Todo se queda en este equipo. Si apuntas cu\303\241ndo entra y sale alguien, d\303\255selo." : "El Observatorio solo escucha lo que cada aparato anuncia en abierto: no env\303\255a nada, no se conecta a nadie y no lee lo que se transmite. Todo se queda en este equipo. Si apuntas cu\303\241ndo entra y sale alguien, d\303\255selo.", 11, C_DIM, 17);
}

/* ---------------------------------------------------------------- la ventana */
static void pinta_cabecera(int x, int y, int w)
{
    static const char *const N[V_N] = { "Radar", "Emisores", "Canales", "Diario", "Lugares", "Opciones" }; int corto = w < 1000;
    disco(x + 34, y + 30, 17, AL(0x30, C_WIFI)); simbolo(I_RADAR, x + 34, y + 30, 10, C_WIFI); int tx0 = x + 60;
    if (w >= 1120) { tx(tx0, y + 18, 24, "Observatorio", 17, C_TXT, 1); tx0 += tw("Observatorio", 17, 1) + 22; } else tx0 += 4;
    int px = tx0 + 4;
    int tot = 8; for (int k = 0; k < V_N; k++) tot += (corto && k != g_vista ? 0 : tw(N[k], 12, 1) + 8) + 38;
    caja(tx0, y + 11, tot, 38, 19, FF(0x000F182A));
    for (int k = 0; k < V_N; k++) {
        int on = k == g_vista, ww = (corto && !on ? 0 : tw(N[k], 12, 1) + 8) + 38; if (on) caja(px, y + 15, ww, 30, 15, FF(0x00223457)); else if (encima(Z_VISTA, k)) caja(px, y + 15, ww, 30, 15, FF(0x00172238));
        simbolo(k, px + 19, y + 30, 7, on ? C_WIFI : C_DIM); if (!corto || on) tx(px + 33, y + 15, 30, N[k], 12, on ? C_TXT : C_DIM, 1);
        zona(px, y + 11, ww, 38, Z_VISTA, k); px += ww;
    }
    boton(x + w - 134, y + 13, 118, 34, g_s.on ? I_PAUSA : I_VAMOS, g_s.on ? "Pausar" : "Escuchar", g_s.on ? 0 : 1, Z_ON, 0);
    if (g_s.demo) { int q = tw("Demostraci\303\263n", 11, 1) + 24, dx = x + w - 146 - q; if (dx > px + 10) { caja(dx, y + 18, q, 24, 12, AL(0x30, C_AMBAR)); txc(dx, q, y + 18, 24, "Demostraci\303\263n", 11, C_AMBAR, 1); } }
}
void obs_gui_init(void)
{
    if (!g_ini) { g_ini = 1; tf_init(&g_tf, g_buf, sizeof g_buf, 0); g_tf.prop = 1; }
    if (!g_f) g_f = (struct obs_fila *)kmalloc(sizeof *g_f * NF);
    if (!g_t && (g_t = (struct tablas *)kmalloc(sizeof *g_t))) { memset(g_t, 0, sizeof *g_t); g_z = g_t->z; g_pos = g_t->pos; }
    obs_srv_abre(); g_gver++;
}
void obs_gui_close(void) {
#ifdef OBS_CASA
    medir_fin();
#endif
    obs_srv_cierra(); obs_radar_libera(&g_r); if (g_f) { kfree(g_f); g_f = 0; g_nf = 0; } g_sel = -1; g_edit = g_cal = 0; g_vista = V_RADAR; }
void obs_gui_render(uint32_t ux, uint32_t uy, uint32_t uw, uint32_t uh, int focused)
{
    (void)focused; int x = (int)ux, y = (int)uy, w = (int)uw, h = (int)uh, tema = fb_tema_puesto();
    if (!g_f) obs_gui_init();
    if (!g_f || !g_t) return;
    fb_tema_pon(0);                                              /* un radar es oscuro tambien con el tema claro */
    fb_fill_rect(ux, uy, uw, uh, C_WIN); g_nz = 0;
    obs_srv_resumen(&g_s); g_nf = g_f ? obs_srv_lista(g_f, NF) : 0;
#ifdef __x86_64__
    if (g_s.bt_hay && !g_s.bt_encendido && !g_s.demo) { static struct bt_ui_estado u; bt_ui(&u); g_s.bt_ocupado = u.ocupado != 0; }
#endif
    if (g_sel >= 0 && !fila(g_sel)) { g_sel = -1; if (g_edit == 1) g_edit = 0; g_cal = 0; }
    pinta_cabecera(x, y, w);
    int cy = y + 62, ch = h - 62 - 14, cx = x + 14, cw = w - 28, pw = 316, panel = g_vista <= V_CANALES && cw > 720;
    if (panel) {
        int px = cx + cw - pw; const struct obs_fila *f = fila(g_sel); caja(px, cy, pw, ch, 16, FF(C_CARD));
        fb_set_clip(px, cy, pw, ch); if (f) pinta_ficha(px, cy, pw, ch, f); else pinta_resumen(px, cy, pw, ch); fb_reset_clip(); cw -= pw + 14;
    }
    fb_set_clip(cx, cy, cw, ch);
#ifdef OBS_CASA
    g_nh = obs_srv_habs(g_h, OBS_HAB_MAX);
    if (g_md && (g_vista != V_RADAR || g_3d != 2)) medir_fin();
    { static int vf, vg;                                            /* SOMA_1076_OBS_GRABADORA: avisar cuando acaba la comprobacion o se guarda la grabacion */
      if (g_s.chk_fin != vf) { vf = g_s.chk_fin; if (vf) mensaje(vf == 1 ? "Informe guardado en " OBS_F_INFORME : vf == 2 ? "Informe guardado en /observatorio_informe.txt" : "No se pudo guardar el informe: en la consola, red observatorio informe", vf > 0 ? C_CON : C_AMBAR); }
      else if (g_s.graba_fin != vg) { vg = g_s.graba_fin; if (vg && !g_s.chk) mensaje(vg == 1 ? "Grabaci\303\263n guardada en " OBS_F_GRABA : vg == 2 ? "Grabaci\303\263n guardada en /observatorio_grabacion.txt" : "No se pudo guardar la grabaci\303\263n", vg > 0 ? C_CON : C_AMBAR); } }
    g_foco_pinta = g_vista == V_RADAR && !g_md && !g_s.giro && !g_s.rec && !g_calc;
    if (g_vista == V_RADAR && g_3d == 2) { pinta_casa(cx, cy, cw, ch); if (g_md) pinta_medir(cx, cy, cw, ch); else if (g_s.giro) pinta_giro(cx, cy, cw, ch); else if (g_s.rec) pinta_recorrido(cx, cy, cw, ch); else if (g_calc) pinta_calculos(cx, cy, cw, ch); } else
#endif
    if (g_vista == V_RADAR) { if (g_3d) pinta_esfera(cx, cy, cw, ch); else pinta_radar(cx, cy, cw, ch); if (g_s.giro) pinta_giro(cx, cy, cw, ch); else if (g_s.rec) pinta_recorrido(cx, cy, cw, ch); else if (g_calc) pinta_calculos(cx, cy, cw, ch); }
    else if (g_vista == V_LISTA) pinta_lista(cx, cy, cw, ch);
    else if (g_vista == V_CANALES) pinta_canales(cx, cy, cw, ch);
    else if (g_vista == V_DIARIO) pinta_diario(cx, cy, cw, ch);
    else if (g_vista == V_ESCENAS) pinta_escenas(cx, cy, cw, ch);
    else pinta_opc(cx, cy, cw, ch);
    fb_reset_clip();
    if (g_msg[0] && timer_get_uptime_ms() - g_msg_t < 4500) { int q = tw(g_msg, 12, 1) + 40, mx = cx + (cw - q) / 2, my = y + h - 58; caja(mx, my, q, 34, 17, FF(0x001C2A47)); borde(mx, my, q, 34, 17, FF(g_msg_col)); txc(mx, q, my, 34, g_msg, 12, C_TXT, 1); }
    fb_tema_pon(tema);
}
int obs_gui_tick(void)
{
    static uint64_t t; uint64_t now = timer_get_uptime_ms(); uint32_t v = g_gver * 31u + obs_srv_ver();
#ifdef OBS_CASA
    if (g_md == 2 || g_md == 4) { if (now - t >= 50) { t = now; return 1; } return 0; }   /* SOMA_1073_OBS_MEDIR: con la camara, cada imagen cuenta */
#endif
    if (obs_srv_preguntas() != g_q_visto) {                      /* SOMA_1067_OBS_PREGUNTA: ha contestado (o no) */
        struct obs_resumen r; obs_srv_resumen(&r);
        { g_q_visto = r.q_fin; if (r.q_ok) mensaje("Ha contestado: mira su ficha", C_CON); else { char t[110]; s_cpy(t, "No ha contestado: ", sizeof t); s_cat(t, r.q_porque, sizeof t); mensaje(t, C_AMBAR); } return 1; } }
    if (g_vista == V_RADAR && obs_srv_on()) { if (now - t >= (hz_mov_on ? 40u : 500u)) { t = now; return 1; } return 0; }   /* el barrido */
    if (g_msg[0] && now - g_msg_t >= 4500) { g_msg[0] = 0; return 1; }
    if (v != g_visto && now - t >= 200) { g_visto = v; t = now; return 1; }
    return 0;
}
uint32_t obs_gui_version(void) { return g_gver * 31u + obs_srv_ver(); }

static void vista(int v) { g_vista = v; g_edit = g_cal = g_dborra = 0; g_dscroll = 0; g_calc = g_geo_conf = 0; }
static void guarda_nombre(void)
{
    if (g_edit == 1) { int q = g_buf[0] != 0; if (obs_srv_etiqueta(g_sel, g_buf) == 0) mensaje(q ? "Nombre guardado: lo reconocer\303\251 la pr\303\263xima vez" : "Nombre quitado", C_CON); else mensaje("No se pudo guardar el nombre", C_ROJO); }
    else if (g_edit == 2) { int k = obs_srv_escena_guarda(g_buf); if (k >= 0) { g_esc = k; mensaje("Lugar guardado: ir\303\251 aprendiendo qu\303\251 es lo normal aqu\303\255", C_CON); } else mensaje("No caben m\303\241s lugares: borra alguno", C_ROJO); }
#ifdef OBS_CASA
    else if (g_edit == 4) { if (g_ca_sel >= 0 && g_ca_sel < g_nh) { struct obs_hab h = g_h[g_ca_sel]; s_cpy(h.nombre, g_buf, sizeof h.nombre); obs_srv_hab_pon(g_ca_sel, &h); ca_trae(); } }
#endif
    else if (g_edit == 3) { if (obs_srv_sitio_marca(g_buf) == 0) mensaje("Sitio guardado: lo reconocer\303\251 por c\303\263mo se oye todo desde aqu\303\255", C_CON); else mensaje(g_buf[0] ? "No se pudo: hace falta o\303\255r al menos dos emisores fijos" : "Sin nombre no se guarda", C_ROJO); }
    g_edit = 0;
}
static void giro_sigue(void)
{
    int fin = g_s.giro_sector == 7; obs_srv_giro(2); if (!fin) return;
    obs_srv_resumen(&g_s); mensaje(g_s.hay_rumbos ? "Direcciones medidas" : "No se distingue de d\303\263nde viene ninguna se\303\261al", g_s.hay_rumbos ? C_CON : C_AMBAR);
}
int obs_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    (void)x; (void)y; (void)w; (void)h; g_gver++;
    if (g_arr_mov > 8) { g_arr_mov = 0; g_arr = 0; return 1; }       /* SOMA_1070_OBS_ESFERA: se acaba de girar la esfera arrastrando: soltar no es pulsar */
    int i = g_nz - 1; for (; i >= 0; i--) if (mx >= g_z[i].x && mx < g_z[i].x + g_z[i].w && my >= g_z[i].y && my < g_z[i].y + g_z[i].h) break;
    if (g_dborra && (i < 0 || g_z[i].a != Z_DI_BORRA_SI)) g_dborra = 0; else if (i >= 0 && g_z[i].a == Z_DI_BORRA_SI) { obs_srv_diario_borra(); g_dborra = 0; mensaje("Diario borrado", C_CON); return 1; }
    if (i < 0) return 1;
    int a = g_z[i].a, id = g_z[i].id;
    switch (a) {
    case Z_VISTA: vista(id); break;
    case Z_ON: obs_srv_pon(!g_s.on); break;
    case Z_EMISOR: g_calc = 0; if (g_sel != id) { g_sel = id; g_edit = g_cal = 0; } else if (g_vista == V_CANALES) g_sel = -1; break;
    case Z_FONDO_MAPA:
#ifdef OBS_CASA
        if (id && g_3d == 2) { casa_fondo(id, mx, my); break; }
#endif
        if (!id) { g_sel = -1; g_edit = g_cal = 0; } break;
    case Z_CERRAR: g_sel = -1; g_edit = g_cal = 0; break;
    case Z_FILTRO: g_filtro ^= id; break;
#ifdef OBS_CASA
    case Z_CASA: casa_pulsa(id); break;
    case Z_MEDIR: if (id != 99) medir_pulsa(id); break;
    case Z_FOCO: foco_pulsa(id); break;
    case Z_HABV: break;
#endif
    case Z_ZOOM: {
#ifdef OBS_CASA
        if (g_3d == 2) { g_ca_z += id; if (g_ca_z < 0) g_ca_z = 0; if (g_ca_z > 6) g_ca_z = 6; break; }
#endif
        int k = g_zoom; if (!k) { for (k = 1; k < NZOOM - 1 && ZOOM[k] < g_alc; k++) { } } k -= id; g_zoom = k < 1 ? 1 : k >= NZOOM ? 0 : k; break; }
    case Z_NOMBRE: { const struct obs_fila *f = fila(g_sel); if (f) { g_edit = 1; g_cal = 0; tf_set(&g_tf, f->conocido ? f->titulo : ""); } break; }
    case Z_NOMBRE_OK: guarda_nombre(); break;
    case Z_NOMBRE_NO: g_edit = 0; break;
    case Z_CAMPO: tf_press(&g_tf, mx, my, keyboard_shift_held()); break;
    case Z_CALIBRA: g_cal = id; g_edit = 0; break;
    case Z_CAL_MM: if (obs_srv_calibra(g_sel, (uint32_t)id) == 0) mensaje("Distancia ajustada", C_CON); else mensaje("No se pudo ajustar: no cuadra con su se\303\261al", C_ROJO); g_cal = 0; break;
#ifdef __x86_64__
    case Z_BT: if (bt_ui_pide(BT_UI_ENCIENDE, 0) == 0) mensaje("Encendiendo el Bluetooth\342\200\246", C_BT); break;
#endif
    case Z_GIRO: g_vista = V_RADAR; g_sel = -1; g_calc = 0; obs_srv_giro(1); break;
    case Z_GIRO_SIG: giro_sigue(); break;
    case Z_GIRO_NO: obs_srv_giro(0); break;
    case Z_REC: g_vista = V_RADAR; g_sel = -1; g_calc = 0; g_guia = 0; g_plan_x = g_plan_y = 0; obs_srv_recorrido(1, 0, 0); break;
    case Z_REC_MOV: { static const int8_t DX[4] = { -1, 0, 0, 1 }, DY[4] = { 0, 1, -1, 0 }; int32_t nx = g_plan_x + DX[id & 3] * 1000, ny = g_plan_y + DY[id & 3] * 1000; if (nx >= -20000 && nx <= 20000 && ny >= -20000 && ny <= 20000) { g_plan_x = nx; g_plan_y = ny; } break; }
    case Z_REC_MIDE: obs_srv_recorrido(2, g_plan_x, g_plan_y); break;
    case Z_REC_FIN: { obs_srv_recorrido(3, 0, 0); obs_srv_resumen(&g_s); char t[60]; t[0] = 0; if (g_s.n_situados) { s_cat(t, "Situados: ", sizeof t); s_num(t, g_s.n_situados, sizeof t); } else s_cat(t, "No se ha podido situar ninguno: prueba con puntos m\303\241s separados", sizeof t); mensaje(t, g_s.n_situados ? C_CON : C_AMBAR); break; }
    case Z_REC_NO: obs_srv_recorrido(0, 0, 0); break;
    case Z_PREGUNTA: if (obs_srv_pregunta(g_sel) == 0) mensaje("Conectando un momento con \303\251l para preguntarle\342\200\246", C_BT); else mensaje("Ahora no se le puede preguntar", C_AMBAR); break;
    case Z_LUGAR: vista(V_ESCENAS); g_esc = g_s.lugar; break;
    case Z_ESC_PLANO: { int k = obs_srv_escena_usa(id); if (k) mensaje("Plano puesto: mira el radar", C_CON); else mensaje("Ninguno de los de ese plano est\303\241 ahora", C_AMBAR); break; }
    case Z_DI_CON: g_dcon = id; g_dscroll = 0; break;
    case Z_DI_BORRA: g_dborra = 1; break;
    case Z_ESC: g_esc = id == g_esc ? -1 : id; break;
    case Z_ESC_NUEVA: g_edit = 2; tf_set(&g_tf, ""); break;
    case Z_ESC_BORRA: obs_srv_escena_borra(id); g_esc = -1; break;
    case Z_OPCION:
#ifdef OBS_CASA
        if (id == 9) { if (obs_srv_graba(!g_s.graba)) mensaje("No hay memoria para grabar", C_ROJO); else if (!g_s.graba) mensaje("Grabando lo que se oye", C_CON); break; }
        if (id == 10) { obs_srv_comprueba(); mensaje("Comprobando: deja el equipo quieto un minuto", C_CON); break; }
#endif
        if (id == 6) obs_srv_situarme(!g_s.situarme); else if (id == 7) obs_srv_plantas(!g_s.plantas); else if (id == 8) obs_srv_mapa(!g_s.mapa); else if (id == 1) obs_srv_con_red(!g_s.con_red); else if (id == 2) obs_srv_fondo(!g_s.fondo); else if (id == 3) obs_srv_avisar(!g_s.avisar); else if (id == 5) obs_srv_nombres(!g_s.nombres); else { g_sel = -1; g_esc = -1; obs_srv_demo(!g_s.demo); if (!g_s.demo) vista(V_RADAR); } break;
    case Z_ENTORNO: obs_srv_entorno(id); break;
    case Z_PISO: if (id == 20) g_piso_sin = !g_piso_sin; else g_piso = g_piso == id - 4 ? 9 : id - 4; break;
    case Z_PISOS: obs_srv_pisos(g_s.pisos_arriba + (id == 1) - (id == 0), g_s.pisos_abajo + (id == 3) - (id == 2), g_s.alto_planta_mm + (id == 5 ? 100 : id == 4 ? -100 : 0), g_s.pisos_ver); if (g_piso != 9) g_piso = 9; break;
    case Z_VISTA3D:
#ifdef OBS_CASA
        if (id == 6) { g_3d = 2; break; }
        if (id == 7) { g_hab_ver = !g_hab_ver; break; }
#endif
        if (id == 5) { obs_srv_pisos(g_s.pisos_arriba, g_s.pisos_abajo, g_s.alto_planta_mm, !g_s.pisos_ver); g_piso = 9; } else if (id <= 1) g_3d = id; else { g_3d = 1; g_yaw2 = id == 2 ? 50 : 0; g_pitch2 = id == 2 ? 48 : id == 3 ? 180 : 0; } break;   /* SOMA_1070_OBS_ESFERA */
    /* SOMA_1069_OBS_POSICION */
    case Z_CALC: if (id == 2) g_calc_e = !g_calc_e; else { g_calc = id; g_geo_conf = 0; if (g_edit == 3) g_edit = 0; if (id) { g_vista = V_RADAR; g_sel = -1; } } break;
    case Z_ANCLA: if (obs_srv_ancla(g_sel, id) == 0) mensaje(id == 2 ? "Planta cambiada" : id ? "Ahora sirve de ancla" : "Ya no se usa de ancla", C_CON); break;
    case Z_SITIO: g_edit = 3; g_geo_conf = 0; tf_set(&g_tf, ""); break;
    case Z_SITIO_BORRA: obs_srv_sitio_borra(id); mensaje("Sitio quitado", C_CON); break;
    case Z_GEO: if (id == 0) g_geo_conf = 1; else { g_geo_conf = 0; if (id == 1) (void)obs_srv_geo(); } break;
    case Z_GUIA_SIG: if (g_guia >= 0 && g_guia < GUIA_N - 1 && g_s.rec_listo) { g_guia++; g_plan_x = GUIA_X[g_guia]; g_plan_y = GUIA_Y[g_guia]; obs_srv_recorrido_alto(g_plan_x, g_plan_y, GUIA_Z[g_guia]); } break;
    case Z_GUIA_NO: g_guia = -1; break;
    default: break;
    }
    return 1;
}
int obs_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held)
{
    (void)x; (void)y; (void)w; (void)h; int r = 0;
    if (held && g_edit) r |= tf_drag(&g_tf, mx, my, held);
    int a = 0, id = 0; for (int i = g_nz - 1; i >= 0; i--) if (mx >= g_z[i].x && mx < g_z[i].x + g_z[i].w && my >= g_z[i].y && my < g_z[i].y + g_z[i].h) { a = g_z[i].a; id = g_z[i].id; break; }
    if (a != g_hov || id != g_hov_id) { g_hov = a; g_hov_id = id; r = 1; }
#ifdef OBS_CASA
    if (g_vista == V_RADAR && g_3d == 2 && !g_s.giro && !g_s.rec && !g_calc) { g_arr = 0; if (g_edit != 4 && !g_md) r |= casa_raton(mx, my, a, id, held); } else
#endif
    if (g_vista == V_RADAR && g_3d == 1 && !g_s.giro && !g_s.rec && !g_calc) {       /* SOMA_1070_OBS_ESFERA: arrastrar gira la esfera (medio grado por pixel) */
        if (!held) g_arr = 0;
        else if (!g_arr) { if (a == Z_FONDO_MAPA || a == Z_EMISOR) { g_arr = 1; g_arr_x = mx; g_arr_y = my; g_arr_mov = 0; } }
        else if (mx != g_arr_x || my != g_arr_y) {
            int dx = mx - g_arr_x, dy = my - g_arr_y; g_arr_mov += (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy); g_arr_x = mx; g_arr_y = my;
            g_yaw2 = ((g_yaw2 - dx) % 720 + 720) % 720; g_pitch2 += dy; if (g_pitch2 < 0) g_pitch2 = 0; if (g_pitch2 > 180) g_pitch2 = 180;
            r = 1;
        }
    } else g_arr = 0;
    if (wheel) {
        if (g_vista == V_LISTA) g_lscroll -= wheel > 0 ? 1 : -1;
        else if (g_vista == V_DIARIO) { g_dscroll -= wheel > 0 ? 1 : -1; if (g_dscroll > g_total_d - 5) g_dscroll = g_total_d - 5; if (g_dscroll < 0) g_dscroll = 0; }
        else if (g_vista == V_RADAR && (a == Z_FONDO_MAPA || a == Z_EMISOR)) { int k = g_zoom; if (!k) for (k = 1; k < NZOOM - 1 && ZOOM[k] < g_r.max_mm; k++) { } k -= wheel > 0 ? 1 : -1; g_zoom = k < 1 ? 1 : k >= NZOOM ? 0 : k; }
        r = 1;
    }
    if (r) g_gver++;
    return r;
}
int obs_gui_key(char c)
{
    g_gver++;
#ifdef OBS_CASA
    if (g_md) { if (c == 27) medir_fin(); else if (c == ' ' && (g_md == 2 || g_md == 4)) medir_pulsa(2); return 1; }   /* SOMA_1073_OBS_MEDIR */
#endif
    if (g_edit) {
        int md = keyboard_last_mods(), r = tf_key(&g_tf, c, (md & 1) || keyboard_ctrl_held(), (md & 2) || keyboard_shift_held());
        if (c == 27 || r == TF_ESC) g_edit = 0; else if (r == TF_ENTER) guarda_nombre();
        return 1;
    }
    if (g_s.giro) { if (c == 27) obs_srv_giro(0); else if ((c == ' ' || c == '\n' || c == '\r') && g_s.giro_listo) giro_sigue(); return 1; }
    if (g_s.rec) { if (c == 27) obs_srv_recorrido(0, 0, 0); return 1; }
    if (c == 27) { if (g_calc) { g_calc = g_geo_conf = 0; return 1; } if (g_cal) { g_cal = 0; return 1; } if (g_sel >= 0) { g_sel = -1; return 1; } return 0; }
    if (c >= '1' && c < '1' + V_N) { vista(c - '1'); return 1; }
    if (c == ' ') { obs_srv_pon(!g_s.on); return 1; }
    if (c == '\t') {                                             /* el siguiente emisor, de cerca a lejos */
        int k = 0; while (k < g_nf && g_f[k].i != g_sel) k++;
        for (int q = 1; q <= g_nf; q++) { int j = (k + q) % (g_nf ? g_nf : 1); if (k >= g_nf) j = q - 1; if (cabeza(j) && (g_vista != V_RADAR || se_ve(&g_f[j]))) { g_sel = g_f[j].i; break; } }
        return 1;
    }
    if ((c == 'n' || c == 'N') && g_sel >= 0) { const struct obs_fila *f = fila(g_sel); if (f) { g_edit = 1; tf_set(&g_tf, f->conocido ? f->titulo : ""); } return 1; }
    return 1;
}
int obs_gui_clip_op(int op) { g_gver++; if (g_edit) { tf_clip(&g_tf, op); return 1; } return 0; }
