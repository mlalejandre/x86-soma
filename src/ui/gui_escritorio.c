/* gui_escritorio.c: SOMA_771_ESCRITORIO: archivos en el escritorio y ordenarlos.
 * NO se compila por separado: lo incluye src/ui/gui.c (despues de gui_arrastre.c).
 *
 * Lo que hay en /usuario/Escritorio sale en el escritorio, en columnas desde la esquina de arriba a la izquierda del area util
 * (la barra puede ir arriba o abajo): un icono por tipo y el nombre en dos lineas. Un clic lo selecciona, doble clic lo abre
 * (como en Archivos), arrastrarlo lo lleva a una ventana (764) o a la Papelera del dock (772). Intro abre y Supr lo manda a la
 * Papelera cuando el escritorio tiene el foco.
 * Soltar archivos en el escritorio los lleva a /usuario/Escritorio (escritorio.c) y, al acabar, pregunta: "Ordenar" los manda a
 * su carpeta segun el tipo (esc_orden.h); "Dejar en el escritorio" los deja ahi hasta que se pida con el clic derecho > Ordenar
 * (uno, o todo el escritorio).
 * Gasta poco: la carpeta se relee cada 2 s como mucho (una lectura de directorio) y solo se repinta si algo cambia; los cortes de
 * los nombres se calculan al leer, no en cada fotograma. */
#include "escritorio.h"
#include "esc_orden.h"
#include "papelera.h"
int keyboard_last_mods(void);                       /* Ctrl 1, Mayus 2, tecla especial 4 (console.c) */

#define ESC_CW 92                                   /* la celda de cada icono */
#define ESC_CH 100
#define ESC_TXT_W 86

static uint32_t esc_len(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void esc_cp(char *d, const char *s, uint32_t max) { uint32_t i = 0; if (!max) return; while (s && s[i] && i + 1 < max) { d[i] = s[i]; i++; } d[i] = 0; }
static void esc_ap(char *d, const char *s, uint32_t max) { uint32_t l = esc_len(d); if (l < max) esc_cp(d + l, s, max - l); }
static void esc_apn(char *d, uint32_t v, uint32_t max) { char t[12]; int k = 0; do { t[k++] = (char)('0' + v % 10u); v /= 10u; } while (v); char u[12]; int j = 0; while (k) u[j++] = t[--k]; u[j] = 0; esc_ap(d, u, max); }

static int esc_sel = -1, esc_hover = -1;
static int esc_pulsa = -1; static int32_t esc_px, esc_py;
static uint64_t esc_t_clic, esc_t_lee, esc_t_prog;
static int esc_ult_clic = -1, esc_listo;
static uint8_t esc_corte[ESC_MAX];                  /* donde se parte el nombre en dos lineas (0 = cabe en una) */

static int esc_utf8_cont(char c) { return ((uint8_t)c & 0xC0) == 0x80; }
/* donde partir: lo mas largo que quepa, mejor tras un espacio, '-', '_' o '.' si lo hay en la segunda mitad */
static uint8_t esc_partir(const char *s)
{
    if (si_text_w(s, 12, 0) <= ESC_TXT_W) return 0;
    char t[256]; uint32_t n = 0, mejor = 0, corte = 0;
    while (s[n] && n < 250) {
        uint32_t k = n + 1; while (s[k] && esc_utf8_cont(s[k])) k++;
        for (uint32_t i = 0; i < k; ++i) t[i] = s[i];
        t[k] = 0;
        if (si_text_w(t, 12, 0) > ESC_TXT_W) break;
        n = k; corte = n;
        if (s[n - 1] == ' ' || s[n - 1] == '-' || s[n - 1] == '_' || s[n - 1] == '.') mejor = n;
    }
    if (mejor && mejor * 2 >= corte) corte = mejor;
    return (uint8_t)(corte > 250 ? 250 : (corte ? corte : 1));
}
static int esc_relee(int forzar)                    /* 1 si ha cambiado */
{
    uint64_t t = timer_get_uptime_ms();
    if (!forzar && esc_listo && t - esc_t_lee < 2000u) return 0;
    esc_t_lee = t;
    int cambia = esc_recarga();
    if (cambia || !esc_listo || forzar) {
        for (int i = 0; i < esc_n(); ++i) esc_corte[i] = esc_partir(esc_item(i)->nombre);
        if (esc_sel >= esc_n()) esc_sel = -1;
        if (esc_hover >= esc_n()) esc_hover = -1;
    }
    esc_listo = 1;
    return cambia;
}

/* ---- donde va cada icono ---- */
struct esc_geom { int32_t x0, y0, filas, cols; };
static void esc_geom(uint32_t W, uint32_t H, struct esc_geom *g)
{
    struct hz_rect a = hz_area_barra(W, H);                             /* SOMA_938_BARRA_ESCONDIDA: nunca debajo de la barra */
    g->x0 = a.x + 12; g->y0 = a.y + 12;
    g->filas = (a.h - 24) / ESC_CH; if (g->filas < 1) g->filas = 1;
    g->cols = (a.w - 24) / ESC_CW; if (g->cols < 1) g->cols = 1;
}
static void esc_celda(const struct esc_geom *g, int i, int32_t *x, int32_t *y) { *x = g->x0 + (i / g->filas) * ESC_CW; *y = g->y0 + (i % g->filas) * ESC_CH; }
static int esc_en(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct esc_geom g; esc_geom(W, H, &g);
    if (mx < g.x0 || my < g.y0) return -1;
    int c = (mx - g.x0) / ESC_CW, f = (my - g.y0) / ESC_CH;
    if (f >= g.filas || c >= g.cols) return -1;
    int i = c * g.filas + f;
    if (i >= esc_n()) return -1;
    int32_t x, y; esc_celda(&g, i, &x, &y);
    if (mx < x + 4 || mx >= x + ESC_CW - 4 || my >= y + ESC_CH - 4) return -1;   /* el hueco entre iconos no es de nadie */
    return i;
}
/* una ventana tapa el sitio de los iconos (no hace falta dibujarlos) */
static int esc_tapado(uint32_t W, uint32_t H)
{
    struct esc_geom g; esc_geom(W, H, &g);
    int n = esc_n(); if (!n) return 1;
    int cols = (n + g.filas - 1) / g.filas;
    int32_t x1 = g.x0 + cols * ESC_CW, y1 = g.y0 + (n < g.filas ? n : g.filas) * ESC_CH;
    for (int i = 0; i < her_num_windows - her_capa_construye; ++i) {   /* SOMA_1606: en la capa, la de arriba no tapa */
        const struct her_win_node *w = &her_windows[i];
        if (hz_tapada_en_pila(i)) continue;
        if ((int32_t)w->x <= g.x0 && (int32_t)w->y <= g.y0 && (int32_t)(w->x + w->w) >= x1 && (int32_t)(w->y + w->h) >= y1) return 1;
    }
    return 0;
}

/* ---- el dibujo ---- */
static uint32_t esc_color_tipo(const struct esc_item *it, const char **ext)
{
    static char e[8]; e[0] = 0;
    char x[12]; if (esc_ext(it->nombre, x, sizeof x)) { int k = 0; while (x[k] && k < 4) { e[k] = (char)(x[k] >= 'a' && x[k] <= 'z' ? x[k] - 32 : x[k]); k++; } e[k] = 0; }
    *ext = e;
    static const uint32_t C[] = { 0xFF22C55Eu, 0xFFA855F7u, 0xFFEC4899u, 0xFFEC4899u, 0xFFEF4444u, 0xFF64748Bu, 0xFF16A34Au, 0xFFF97316u,
                                  0xFF0EA5E9u, 0xFF8B5CF6u, 0xFF78716Cu, 0xFF3B82F6u, 0xFF06B6D4u, 0xFFF59E0Bu, 0xFF7C3AEDu };
    int t = esc_tipo(it->nombre, it->es_dir);
    return t >= 0 && t < (int)(sizeof C / sizeof C[0]) ? C[t] : 0xFF94A3B8u;
}
/* el icono, centrado en cx, con la parte de arriba en y (48 x 52) */
static void esc_icono(const struct esc_item *it, int32_t cx, int32_t y, int grande)
{
    int32_t s = grande ? 1 : 0;
    if (it->es_dir) {
        fb_fill_rrect_aa(cx - 24 - s, y + 6, 20, 10, 3, 0xFFC99A2Eu);
        fb_fill_rrect_aa(cx - 24 - s, y + 10, 48 + 2 * s, 38 + s, 5, 0xFFE9B949u);
        fb_fill_rrect_aa(cx - 24 - s, y + 16, 48 + 2 * s, 32 + s, 5, 0xFFF4C95Du);
        return;
    }
    const char *ext; uint32_t col = esc_color_tipo(it, &ext);
    int32_t x = cx - 19, w = 38, h = 50;
    fb_fill_rrect_aa(x + 1, y + 3, w, h, 5, 0x55000000u);                 /* sombra */
    fb_fill_rrect_aa(x, y + 1, w, h, 5, 0xFFF1F5F9u);
    fb_fill_rect((uint32_t)(x + w - 12), (uint32_t)(y + 1), 12, 12, 0x00CBD5E1);   /* la esquina doblada */
    fb_fill_rrect_aa(x + 5, y + 12, w - 16, 3, 1, 0xFFCBD5E1u);
    fb_fill_rrect_aa(x + 5, y + 18, w - 10, 3, 1, 0xFFCBD5E1u);
    fb_fill_rrect_aa(x - 4, y + 28, w + 8, 16, 4, col);                     /* la banda con la extension */
    if (ext[0]) si_text_c(x - 4, y + 28, w + 8, 16, ext, 10, 0x00FFFFFF, 1);
}
static void esc_texto_sombra(int32_t x, int32_t y, int32_t w, int32_t h, const char *s, int centrado, uint32_t col)
{
    if (centrado) { si_text_c(x + 1, y + 1, w, h, s, 12, 0x00000000, 0); si_text_c(x, y, w, h, s, 12, col, 0); }
    else { si_text_fit(x + 1, y + 1, h, s, w, 12, 0x00000000, 0); si_text_fit(x, y, h, s, w, 12, col, 0); }
}
static void esc_dibuja(uint32_t W, uint32_t H)
{
    if (gui_bloqueo_activo) return;
    esc_relee(0);
    int n = esc_n();
    if (!n && !esc_ocupado()) return;
    if (esc_tapado(W, H) && !esc_ocupado()) return;
    struct esc_geom g; esc_geom(W, H, &g);
    for (int i = 0; i < n && i < g.filas * g.cols; ++i) {
        const struct esc_item *it = esc_item(i);
        int32_t x, y; esc_celda(&g, i, &x, &y);
        int sel = i == esc_sel, hov = i == esc_hover;
        if (sel) { fb_fill_rrect_aa(x + 4, y + 2, ESC_CW - 8, ESC_CH - 6, 10, 0x6638BDF8u); fb_stroke_rrect_aa(x + 4, y + 2, ESC_CW - 8, ESC_CH - 6, 10, 0xAA7DD3FCu); }
        else if (hov) fb_fill_rrect_aa(x + 4, y + 2, ESC_CW - 8, ESC_CH - 6, 10, 0x30FFFFFFu);
        esc_icono(it, x + ESC_CW / 2, y + 6, hov || sel);
        int32_t tx = x + (ESC_CW - ESC_TXT_W) / 2, ty = y + 62;
        uint8_t c = esc_corte[i];
        if (!c) esc_texto_sombra(tx, ty, ESC_TXT_W, 16, it->nombre, 1, 0x00F8FAFC);
        else {
            char l1[256]; uint32_t k = 0; for (; k < c && it->nombre[k]; ++k) l1[k] = it->nombre[k];
            l1[k] = 0;
            esc_texto_sombra(tx, ty, ESC_TXT_W, 16, l1, 1, 0x00F8FAFC);
            const char *r = it->nombre + k;
            if (si_text_w(r, 12, 0) <= ESC_TXT_W) esc_texto_sombra(tx, ty + 15, ESC_TXT_W, 16, r, 1, 0x00F8FAFC);
            else esc_texto_sombra(tx, ty + 15, ESC_TXT_W, 16, r, 0, 0x00F8FAFC);
        }
    }
    if (esc_ocupado()) {                                                /* lo que esta pasando, abajo a la izquierda */
        char p[96]; esc_progreso(p, sizeof p);
        struct hz_rect a = hz_area_util(W, H);
        int32_t w = si_text_w(p, 12, 0) + 40, x = a.x + 14, y = a.y + a.h - 44;
        fb_fill_rrect_aa(x, y, w, 30, 15, 0xE0141B29u);
        fb_stroke_rrect_aa(x, y, w, 30, 15, 0xFF334055u);
        uint32_t f = (uint32_t)(timer_get_uptime_ms() / 120) % 8;           /* un punto que gira */
        static const int8_t dx[8] = { 0, 4, 6, 4, 0, -4, -6, -4 }, dy[8] = { -6, -4, 0, 4, 6, 4, 0, -4 };
        fb_fill_rrect_aa(x + 16 + dx[f] - 2, y + 15 + dy[f] - 2, 5, 5, 2, 0xFF38BDF8u);
        si_text(x + 30, y, 30, p, 12, 0x00E2E8F0, 0);
    }
}

/* ---- abrir, ordenar, papelera ---- */
static void esc_abre(int i, uint32_t W, uint32_t H)
{
    const struct esc_item *it = esc_item(i);
    if (!it) return;
    char r[600]; esc_ruta(i, r, sizeof r);
    if (it->es_dir) { her_open_app_path(APP_FILE_MANAGER, r, W, H); return; }
    char out[600]; out[0] = 0;
    int a = fm_abre_ruta(r, out, sizeof out);
    if (a == 2 && out[0]) her_open_app_path(APP_IMAGE_VIEWER, out, W, H);
}
static void esc_ordena_uno(int i)
{
    const struct esc_item *it = esc_item(i);
    if (!it) return;
    if (esc_ordena(it->nombre)) clip_toast("Espera a que termine lo que est\303\241 haciendo el escritorio");
}
static void esc_papelera(int i)
{
    char r[600]; esc_ruta(i, r, sizeof r);
    char m[200]; m[0] = 0;
    if (pap_mueve(r, m, sizeof m) == 0) { clip_toast(m[0] ? m : "Movido a la Papelera"); fm_avisa_cambio(ESC_DIR); }
    else clip_toast(m[0] ? m : "No se pudo mover a la Papelera");
    esc_sel = -1;
    esc_relee(1);
}

/* ---- el raton y las teclas ---- */
/* un clic con el izquierdo en el escritorio vacio (sin ventana debajo) */
static int esc_clic(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    esc_relee(0);
    int i = esc_en(mx, my, W, H);
    uint64_t t = timer_get_uptime_ms();
    int doble = i >= 0 && i == esc_ult_clic && t - esc_t_clic < 450u;
    esc_ult_clic = i; esc_t_clic = t;
    esc_sel = i;
    esc_pulsa = i; esc_px = mx; esc_py = my;
    if (doble) { esc_pulsa = -1; esc_ult_clic = -1; esc_abre(i, W, H); }
    return 1;
}
/* el raton se mueve: el resaltado y, con el boton pulsado sobre un icono, empezar a arrastrarlo. 1 = repintar */
static int esc_mueve(int32_t mx, int32_t my, int boton, uint32_t W, uint32_t H)
{
    if (!boton) esc_pulsa = -1;
    if (esc_pulsa >= 0 && boton) {
        int32_t dx = mx - esc_px, dy = my - esc_py;
        if (dx * dx + dy * dy > 36) {
            int i = esc_pulsa; esc_pulsa = -1;
            const struct esc_item *it = esc_item(i);
            char r[600]; esc_ruta(i, r, sizeof r);
            if (it && arr_empieza(ARR_RUTAS, r, esc_len(r), it->nombre, 1, it->es_dir) == 0) { arr_mueve(); return 1; }
        }
        return 0;
    }
    int h = -1;
    if (!boton) {
        int encima = 0;
        for (int k = 0; k < her_num_windows; ++k) { const struct her_win_node *w = &her_windows[k]; if (mx >= (int32_t)w->x && mx < (int32_t)(w->x + w->w) && my >= (int32_t)w->y && my < (int32_t)(w->y + w->h)) { encima = 1; break; } }
        if (!encima && !hz_raton_barra(mx, my, 0)) h = esc_en(mx, my, W, H);   /* SOMA_938 */
    }
    if (h != esc_hover) { esc_hover = h; return 1; }
    return 0;
}
/* una tecla con el escritorio delante (sin ventana activa). 1 = era suya */
static int esc_tecla(char c, uint32_t W, uint32_t H)
{
    if (esc_sel < 0 || esc_sel >= esc_n()) return 0;
    int ext = (keyboard_last_mods() & 4) != 0;
    if (c == '\r' || c == '\n') { esc_abre(esc_sel, W, H); return 1; }
    if (c == 4 && ext) { esc_papelera(esc_sel); return 1; }                       /* Supr */
    if (c == 27) { esc_sel = -1; return 1; }
    return 0;
}

/* ---- el menu del clic derecho ---- */
enum { ESCM_ABRIR = 1, ESCM_ORDENAR, ESCM_ARCHIVOS, ESCM_PAPELERA, ESCM_ORDENAR_TODO, ESCM_CARPETA, ESCM_FONDO };
struct esc_menu { int32_t px, py; int n, op[8], elegida, item; struct hz_rect r; char ordenar[160]; };
static const char *esc_menu_txt(const struct esc_menu *M, int op)
{
    switch (op) {
    case ESCM_ABRIR: return "Abrir";
    case ESCM_ORDENAR: return M->ordenar;
    case ESCM_ARCHIVOS: return "Mostrar en Archivos";
    case ESCM_PAPELERA: return "Mover a la Papelera";
    case ESCM_ORDENAR_TODO: return "Ordenar el escritorio";
    case ESCM_CARPETA: return "Abrir la carpeta Escritorio";
    default: return "Fondo de pantalla...";
    }
}
static int esc_menu_activa(int op) { return op != ESCM_ORDENAR_TODO || (esc_n() > 0 && !esc_ocupado()); }
static void esc_menu_geom(struct esc_menu *M, uint32_t W, uint32_t H)
{
    int32_t w = 250;
    for (int i = 0; i < M->n; ++i) { int32_t t = si_text_w(esc_menu_txt(M, M->op[i]), 14, 0) + 64; if (t > w) w = t; }
    if (w > 420) w = 420;
    M->r.w = w; M->r.h = M->n * 36 + 12;
    M->r.x = M->px + 2; M->r.y = M->py + 2;
    if (M->r.x + M->r.w > (int32_t)W - 8) M->r.x = M->px - M->r.w - 2;
    if (M->r.y + M->r.h > (int32_t)H - 8) M->r.y = M->py - M->r.h - 2;
    if (M->r.x < 8) M->r.x = 8;
    if (M->r.y < 8) M->r.y = 8;
}
static void esc_menu_icono(int op, int32_t cx, int32_t cy, uint32_t c)
{
    switch (op) {
    case ESCM_ABRIR: si_icon(SI_GOTO, cx, cy, 14, c); break;
    case ESCM_ORDENAR: case ESCM_ORDENAR_TODO:                          /* tres rayas que se ordenan */
        fb_fill_rect((uint32_t)(cx - 7), (uint32_t)(cy - 5), 14, 2, c); fb_fill_rect((uint32_t)(cx - 7), (uint32_t)(cy - 1), 10, 2, c); fb_fill_rect((uint32_t)(cx - 7), (uint32_t)(cy + 3), 6, 2, c); break;
    case ESCM_ARCHIVOS: case ESCM_CARPETA: si_icon(SI_FOLDER, cx, cy, 14, c); break;
    case ESCM_PAPELERA: si_icon(SI_TRASH, cx, cy, 14, 0x00FB7185u); break;
    default: si_icon(SI_IMAGE, cx, cy, 14, c); break;
    }
}
static void esc_menu_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct esc_menu *M = (struct esc_menu *)ctx;
    esc_menu_geom(M, W, H);
    fb_draw_shadow(M->r.x, M->r.y, M->r.w, M->r.h, 12, 18, 6, 0x90000000u);
    fb_fill_rrect_aa(M->r.x, M->r.y, M->r.w, M->r.h, 12, 0xF8161D2Bu);
    fb_stroke_rrect_aa(M->r.x, M->r.y, M->r.w, M->r.h, 12, 0xFF334055u);
    for (int i = 0; i < M->n; ++i) {
        struct hz_rect f = { M->r.x + 6, M->r.y + 6 + i * 36, M->r.w - 12, 32 };
        int act = esc_menu_activa(M->op[i]);
        if (act && hz_dentro(f, mouse_x, mouse_y)) fb_fill_rrect_aa(f.x, f.y, f.w, f.h, 7, M->op[i] == ESCM_PAPELERA ? 0xFF4A1D2Bu : 0xFF1B2644u);
        esc_menu_icono(M->op[i], f.x + 18, f.y + f.h / 2, act ? 0x0094C8FFu : 0x00475569u);
        si_text_fit(f.x + 38, f.y, f.h, esc_menu_txt(M, M->op[i]), f.w - 46, 14, !act ? 0x00566379u : M->op[i] == ESCM_PAPELERA ? 0x00FCA5A5u : 0x00E8EEF8u, 0);
    }
    fb_reset_clip();
}
static int esc_menu_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct esc_menu *M = (struct esc_menu *)ctx;
    esc_menu_geom(M, W, H);
    if (!hz_dentro(M->r, mx, my)) return 1;
    int i = (my - M->r.y - 6) / 36;
    if (i >= 0 && i < M->n && esc_menu_activa(M->op[i])) { M->elegida = M->op[i]; return 1; }
    return 0;
}
static int esc_menu_tec(void *ctx, char c) { (void)ctx; return c == 27; }
/* el clic derecho en el escritorio vacio */
static void esc_menu(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    static struct esc_menu M;
    esc_relee(0);
    M.n = 0; M.elegida = 0; M.px = mx; M.py = my;
    M.item = esc_en(mx, my, W, H);
    if (M.item >= 0) {
        const struct esc_item *it = esc_item(M.item);
        esc_sel = M.item;
        const char *corto = 0; esc_destino(it->nombre, it->es_dir, &corto);
        esc_cp(M.ordenar, "Ordenar (a ", sizeof M.ordenar); esc_ap(M.ordenar, corto, sizeof M.ordenar); esc_ap(M.ordenar, ")", sizeof M.ordenar);
        M.op[M.n++] = ESCM_ABRIR; M.op[M.n++] = ESCM_ORDENAR; M.op[M.n++] = ESCM_ARCHIVOS; M.op[M.n++] = ESCM_PAPELERA;
    } else {
        esc_sel = -1;
        M.op[M.n++] = ESCM_ORDENAR_TODO; M.op[M.n++] = ESCM_CARPETA; M.op[M.n++] = ESCM_FONDO;
    }
    hz_modal(&M, 0, esc_menu_dib, esc_menu_cli, esc_menu_tec);
    switch (M.elegida) {
    case ESCM_ABRIR: esc_abre(M.item, W, H); break;
    case ESCM_ORDENAR: esc_ordena_uno(M.item); break;
    case ESCM_ARCHIVOS: case ESCM_CARPETA: her_open_app_path(APP_FILE_MANAGER, ESC_DIR, W, H); break;
    case ESCM_PAPELERA: esc_papelera(M.item); break;
    case ESCM_ORDENAR_TODO: if (esc_ordena(0)) clip_toast("Espera a que termine lo que est\303\241 haciendo el escritorio"); break;
    case ESCM_FONDO: hz_fondo_elige(); break;
    default: break;
    }
}

/* ---- la pregunta al soltar: ordenar? ---- */
struct esc_preg { const char *nombres; int n, elegida, hover; struct hz_rect r, si, no; };
static void esc_preg_geom(struct esc_preg *P, uint32_t W, uint32_t H)
{
    int filas = P->n < 4 ? P->n : 4;
    P->r.w = 500; P->r.h = 96 + filas * 30 + (P->n > 4 ? 22 : 0) + 96;
    struct hz_rect a = hz_area_util(W, H);
    P->r.x = a.x + (a.w - P->r.w) / 2; P->r.y = a.y + (a.h - P->r.h) / 2;
    P->no.w = 190; P->no.h = 38; P->no.x = P->r.x + P->r.w - 24 - P->no.w; P->no.y = P->r.y + P->r.h - 24 - P->no.h;
    P->si.w = 130; P->si.h = 38; P->si.x = P->no.x - 10 - P->si.w; P->si.y = P->no.y;
}
static void esc_preg_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct esc_preg *P = (struct esc_preg *)ctx;
    esc_preg_geom(P, W, H);
    struct hz_rect r = P->r;
    fb_draw_shadow(r.x, r.y, r.w, r.h, 16, 24, 10, 0xA0000000u);
    fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 16, 0xFA161D2Bu);
    fb_stroke_rrect_aa(r.x, r.y, r.w, r.h, 16, 0xFF334055u);
    char t[300];
    const char *nl = P->nombres; uint32_t l0 = 0; while (nl[l0] && nl[l0] != '\n') l0++;
    if (P->n == 1) {
        char nm[200]; uint32_t k = 0; for (; k < l0 && k + 1 < sizeof nm; ++k) nm[k] = nl[k];
        nm[k] = 0;
        esc_cp(t, "\302\277Ordenar \302\253", sizeof t); esc_ap(t, nm, sizeof t); esc_ap(t, "\302\273?", sizeof t);
    } else { esc_cp(t, "\302\277Ordenar estos ", sizeof t); esc_apn(t, (uint32_t)P->n, sizeof t); esc_ap(t, " archivos?", sizeof t); }
    si_text_fit(r.x + 28, r.y + 22, 30, t, r.w - 56, 18, 0x00F8FAFC, 1);
    si_text(r.x + 28, r.y + 54, 22, P->n == 1 ? "Ir\303\241 a su carpeta de Mi unidad, seg\303\272n su tipo:" : "Cada uno ir\303\241 a su carpeta de Mi unidad, seg\303\272n su tipo:", 13, 0x0094A3B8, 0);
    int32_t y = r.y + 86;
    const char *p = P->nombres;
    for (int i = 0; i < P->n && i < 4; ++i) {
        char nm[256]; uint32_t k = 0;
        while (p[k] && p[k] != '\n' && k + 1 < sizeof nm) { nm[k] = p[k]; k++; }
        nm[k] = 0;
        p += k; if (*p == '\n') p++;
        const char *corto = 0; esc_destino(nm, 0, &corto);
        struct esc_item it; esc_cp(it.nombre, nm, sizeof it.nombre); it.es_dir = 0; it.tam = 0;
        const char *ext; uint32_t col = esc_color_tipo(&it, &ext);
        fb_fill_rrect_aa(r.x + 28, y + 7, 16, 16, 4, col);
        int32_t mitad = (r.w - 56 - 26) / 2;
        si_text_fit(r.x + 54, y, 30, nm, mitad - 10, 13, 0x00E2E8F0, 0);
        si_text(r.x + 54 + mitad - 4, y, 30, "\342\206\222", 13, 0x0064748B, 0);
        si_text_fit(r.x + 54 + mitad + 16, y, 30, corto, mitad - 16, 13, 0x0086EFAC, 0);
        y += 30;
    }
    if (P->n > 4) { char m[40]; esc_cp(m, "y ", sizeof m); esc_apn(m, (uint32_t)(P->n - 4), sizeof m); esc_ap(m, " m\303\241s", sizeof m); si_text(r.x + 54, y, 22, m, 12, 0x0064748B, 0); y += 22; }
    si_text(r.x + 28, y + 8, 20, "Si no, se quedan en el escritorio: clic derecho > Ordenar, cuando quieras.", 12, 0x0064748B, 0);
    P->hover = hz_dentro(P->si, mouse_x, mouse_y) ? 1 : hz_dentro(P->no, mouse_x, mouse_y) ? 2 : 0;
    fb_fill_rrect_aa(P->si.x, P->si.y, P->si.w, P->si.h, 10, P->hover == 1 ? 0xFF1D7FE0u : 0xFF0B6BCBu);
    si_text_c(P->si.x, P->si.y, P->si.w, P->si.h, "Ordenar", 14, 0x00FFFFFF, 1);
    fb_fill_rrect_aa(P->no.x, P->no.y, P->no.w, P->no.h, 10, P->hover == 2 ? 0xFF2E3A50u : 0xFF252E40u);
    si_text_c(P->no.x, P->no.y, P->no.w, P->no.h, "Dejar en el escritorio", 14, 0x00E2E8F0, 0);
    fb_reset_clip();
}
static int esc_preg_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct esc_preg *P = (struct esc_preg *)ctx;
    esc_preg_geom(P, W, H);
    if (hz_dentro(P->si, mx, my)) { P->elegida = 1; return 1; }
    if (hz_dentro(P->no, mx, my)) { P->elegida = 2; return 1; }
    return 0;
}
static int esc_preg_tec(void *ctx, char c)
{
    struct esc_preg *P = (struct esc_preg *)ctx;
    if (c == '\r' || c == '\n') { P->elegida = 1; return 1; }
    if (c == 27) { P->elegida = 2; return 1; }
    return 0;
}
static void esc_pregunta(const char *nombres)
{
    static struct esc_preg P;
    P.nombres = nombres; P.n = 0; P.elegida = 0; P.hover = 0;
    for (const char *s = nombres; *s; ++s) if (*s == '\n') P.n++;
    if (!P.n) return;
    hz_modal(&P, 1, esc_preg_dib, esc_preg_cli, esc_preg_tec);
    if (P.elegida == 1 && esc_ordena(nombres)) clip_toast("Espera a que termine lo que est\303\241 haciendo el escritorio");
}

/* ---- cada vuelta del bucle: releer, el progreso y lo acabado. 1 = repintar ---- */
static int esc_tick(uint32_t W, uint32_t H)
{
    (void)W; (void)H;
    if (gui_bloqueo_activo) return 0;
    int r = 0;
    uint64_t t = timer_get_uptime_ms();
    if (t - esc_t_lee >= 2000u && esc_relee(0)) r = 1;
    if (esc_ocupado() && t - esc_t_prog >= 200u) { esc_t_prog = t; r = 1; }
    static char msg[200], nombres[4096];
    if (esc_resultado(msg, sizeof msg, nombres, sizeof nombres)) {
        esc_relee(1);
        if (msg[0]) clip_toast(msg);
        her_refresh_all(); fb_present();
        if (nombres[0]) esc_pregunta(nombres);
        r = 1;
    }
    return r;
}
