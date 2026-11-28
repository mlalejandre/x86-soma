/* SOMA_370_SSH: ver vt_core.h */
#include "vt_core.h"

void *kmalloc(unsigned long n);
void  kfree(void *p);

static const uint32_t BASE16[16] = {
    0x1E1E2E, 0xE06C75, 0x98C379, 0xE5C07B, 0x61AFEF, 0xC678DD, 0x56B6C2, 0xD7DAE0,
    0x5C6370, 0xFF7B86, 0xB5E890, 0xFFD787, 0x82C3FF, 0xE09CFF, 0x7FE0EA, 0xFFFFFF };
uint32_t vt_paleta(int i)
{
    if (i < 0) i = 0;
    if (i < 16) return BASE16[i];
    if (i < 232) { i -= 16; static const uint8_t L[6] = { 0, 95, 135, 175, 215, 255 }; return (uint32_t)L[i / 36] << 16 | (uint32_t)L[i / 6 % 6] << 8 | L[i % 6]; }
    if (i < 256) { uint32_t g = (uint32_t)(8 + (i - 232) * 10); return g << 16 | g << 8 | g; }
    return 0xFFFFFF;
}
static struct vt_celda vacia(const struct vt *t) { struct vt_celda c = { ' ', VT_DEF, t->bg, 0 }; return c; }
static struct vt_celda *P(struct vt *t) { return t->en_alt ? t->alt : t->pant; }
static struct vt_celda *C(struct vt *t, int f, int c) { return &P(t)[f * VT_COLS_MAX + c]; }
static void limpia(struct vt *t, int f, int c0, int c1) { for (int c = c0; c <= c1 && c < t->cols; c++) if (c >= 0) *C(t, f, c) = vacia(t); }
static void copia_fila(struct vt *t, int a, int b) { struct vt_celda *s = C(t, b, 0), *d = C(t, a, 0); for (int c = 0; c < VT_COLS_MAX; c++) d[c] = s[c]; }

int vt_init(struct vt *t, int cols, int filas)
{
    for (unsigned i = 0; i < sizeof *t; i++) ((uint8_t *)t)[i] = 0;
    unsigned long pant = (unsigned long)VT_FILAS_MAX * VT_COLS_MAX * sizeof(struct vt_celda);
    t->pant = (struct vt_celda *)kmalloc(pant); t->alt = (struct vt_celda *)kmalloc(pant);
    t->hist = (struct vt_celda *)kmalloc((unsigned long)VT_HIST * VT_COLS_MAX * sizeof(struct vt_celda));
    t->hist_cols = (uint16_t *)kmalloc(VT_HIST * sizeof(uint16_t));
    if (!t->pant || !t->alt || !t->hist || !t->hist_cols) { vt_libera(t); return -1; }
    t->cols = cols < 2 ? 2 : cols > VT_COLS_MAX ? VT_COLS_MAX : cols;
    t->filas = filas < 2 ? 2 : filas > VT_FILAS_MAX ? VT_FILAS_MAX : filas;
    vt_reinicia(t);
    return 0;
}
void vt_libera(struct vt *t)
{
    if (t->pant) kfree(t->pant);
    if (t->alt) kfree(t->alt);
    if (t->hist) kfree(t->hist);
    if (t->hist_cols) kfree(t->hist_cols);
    t->pant = t->alt = t->hist = 0; t->hist_cols = 0;
}
void vt_reinicia(struct vt *t)
{
    t->fg = t->bg = VT_DEF; t->at = 0;
    for (int f = 0; f < VT_FILAS_MAX; f++) for (int c = 0; c < VT_COLS_MAX; c++) { t->pant[f * VT_COLS_MAX + c] = vacia(t); t->alt[f * VT_COLS_MAX + c] = vacia(t); }
    t->en_alt = 0; t->hist_n = t->hist_ini = 0; t->vista = 0;
    t->cx = t->cy = t->sx = t->sy = 0; t->arriba = 0; t->abajo = t->filas - 1;
    t->pend_ajuste = 0; t->app_cursor = 0; t->cursor_visible = 1; t->autoajuste = 1; t->origen = 0; t->insertar = 0; t->corchetes = 0; t->app_teclado = 0;
    t->g0 = t->g1 = t->gl = 0; t->est = 0; t->u8n = 0; t->respn = 0; t->titulo[0] = 0;
    for (int c = 0; c < VT_COLS_MAX; c++) t->tabs[c] = c % 8 == 0 && c;
    t->ver++;
}
static void al_historial(struct vt *t, int f)
{
    if (t->en_alt) return;
    int i = t->hist_n < VT_HIST ? (t->hist_ini + t->hist_n) % VT_HIST : t->hist_ini;
    struct vt_celda *d = &t->hist[(unsigned long)i * VT_COLS_MAX], *s = C(t, f, 0);
    for (int c = 0; c < VT_COLS_MAX; c++) d[c] = s[c];
    t->hist_cols[i] = (uint16_t)t->cols;
    if (t->hist_n < VT_HIST) t->hist_n++; else t->hist_ini = (t->hist_ini + 1) % VT_HIST;
    if (t->vista) { t->vista++; if (t->vista > t->hist_n) t->vista = t->hist_n; }
}
static void sube(struct vt *t, int a, int b, int n)          /* la zona [a,b] sube n filas */
{
    if (n <= 0) return;
    if (n > b - a + 1) n = b - a + 1;
    for (int k = 0; k < n; k++) {
        if (a == 0) al_historial(t, 0);
        for (int f = a; f < b; f++) copia_fila(t, f, f + 1);
        limpia(t, b, 0, VT_COLS_MAX - 1);
    }
}
static void baja(struct vt *t, int a, int b, int n)
{
    if (n <= 0) return;
    if (n > b - a + 1) n = b - a + 1;
    for (int k = 0; k < n; k++) { for (int f = b; f > a; f--) copia_fila(t, f, f - 1); limpia(t, a, 0, VT_COLS_MAX - 1); }
}
static void salto(struct vt *t)                               /* LF */
{
    t->pend_ajuste = 0;
    if (t->cy == t->abajo) sube(t, t->arriba, t->abajo, 1);
    else if (t->cy < t->filas - 1) t->cy++;
}
static void sube_cursor(struct vt *t)                         /* RI */
{
    if (t->cy == t->arriba) baja(t, t->arriba, t->abajo, 1);
    else if (t->cy > 0) t->cy--;
}
static uint32_t dec_lineas(uint32_t c)
{
    static const uint16_t M[32] = { 0x25C6, 0x2592, 0x2409, 0x240C, 0x240D, 0x240A, 0x00B0, 0x00B1, 0x2424, 0x240B, 0x2518, 0x2510, 0x250C, 0x2514, 0x253C, 0x23BA,
                                    0x23BB, 0x2500, 0x23BC, 0x23BD, 0x251C, 0x2524, 0x2534, 0x252C, 0x2502, 0x2264, 0x2265, 0x03C0, 0x2260, 0x00A3, 0x00B7, ' ' };
    return c >= 0x60 && c <= 0x7E ? M[c - 0x60] : c;
}
static int ancho_cp(uint32_t cp)                              /* 2 = caracter ancho (CJK, emojis) */
{
    return (cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) || (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xF900 && cp <= 0xFAFF) ||
           (cp >= 0xFE30 && cp <= 0xFE4F) || (cp >= 0xFF00 && cp <= 0xFF60) || (cp >= 0xFFE0 && cp <= 0xFFE6) || (cp >= 0x1F300 && cp <= 0x1FAFF) ? 2 : 1;
}
static void pon(struct vt *t, uint32_t cp)
{
    if ((t->gl ? t->g1 : t->g0) && cp < 0x80) cp = dec_lineas(cp);
    if (cp >= 0x300 && cp <= 0x36F) return;                      /* acentos combinados: fuera */
    int w = ancho_cp(cp);
    if (t->pend_ajuste) { if (t->autoajuste) { t->cx = 0; salto(t); } t->pend_ajuste = 0; }
    if (w == 2 && t->cx == t->cols - 1) { if (t->autoajuste) { limpia(t, t->cy, t->cx, t->cx); t->cx = 0; salto(t); } else return; }
    if (t->insertar) { struct vt_celda *f = C(t, t->cy, 0); for (int c = t->cols - 1; c >= t->cx + w; c--) f[c] = f[c - w]; }
    struct vt_celda *x = C(t, t->cy, t->cx);
    x->cp = cp; x->fg = t->fg; x->bg = t->bg; x->at = t->at;
    if (w == 2) { struct vt_celda *y = C(t, t->cy, t->cx + 1); y->cp = 0; y->fg = t->fg; y->bg = t->bg; y->at = t->at; }
    t->ultimo = cp;
    if (t->cx + w >= t->cols) { t->cx = t->cols - 1; t->pend_ajuste = 1; }
    else t->cx += w;
}
static int P1(const struct vt *t, int i, int def) { return i < t->npar && t->par[i] > 0 ? t->par[i] : def; }
static void ve_a(struct vt *t, int f, int c)
{
    int top = t->origen ? t->arriba : 0, bot = t->origen ? t->abajo : t->filas - 1;
    f += top;
    t->cy = f < top ? top : f > bot ? bot : f;
    t->cx = c < 0 ? 0 : c >= t->cols ? t->cols - 1 : c;
    t->pend_ajuste = 0;
}
static void responde(struct vt *t, const char *s) { while (*s && t->respn + 1 < (int)sizeof t->resp) t->resp[t->respn++] = *s++; t->resp[t->respn] = 0; }
static void num(char *o, int *k, int v) { char b[12]; int n = 0; if (v < 0) v = 0; do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) o[(*k)++] = b[--n]; }
static void sgr(struct vt *t)
{
    if (!t->npar) { t->fg = t->bg = VT_DEF; t->at = 0; return; }
    for (int i = 0; i < t->npar; i++) {
        int p = t->par[i] < 0 ? 0 : t->par[i];
        if (p == 0) { t->fg = t->bg = VT_DEF; t->at = 0; }
        else if (p == 1) t->at |= VTA_NEGRITA; else if (p == 2) t->at |= VTA_TENUE; else if (p == 3) t->at |= VTA_CURSIVA; else if (p == 4) t->at |= VTA_SUBRAYA;
        else if (p == 7) t->at |= VTA_INVERSO; else if (p == 8) t->at |= VTA_OCULTO; else if (p == 9) t->at |= VTA_TACHADO;
        else if (p == 21 || p == 22) t->at &= (uint8_t)~(VTA_NEGRITA | VTA_TENUE); else if (p == 23) t->at &= (uint8_t)~VTA_CURSIVA; else if (p == 24) t->at &= (uint8_t)~VTA_SUBRAYA;
        else if (p == 27) t->at &= (uint8_t)~VTA_INVERSO; else if (p == 28) t->at &= (uint8_t)~VTA_OCULTO; else if (p == 29) t->at &= (uint8_t)~VTA_TACHADO;
        else if (p >= 30 && p <= 37) t->fg = vt_paleta(p - 30); else if (p == 39) t->fg = VT_DEF;
        else if (p >= 40 && p <= 47) t->bg = vt_paleta(p - 40); else if (p == 49) t->bg = VT_DEF;
        else if (p >= 90 && p <= 97) t->fg = vt_paleta(p - 90 + 8); else if (p >= 100 && p <= 107) t->bg = vt_paleta(p - 100 + 8);
        else if (p == 38 || p == 48) {
            uint32_t col = VT_DEF;
            if (i + 2 < t->npar && t->par[i + 1] == 5) { col = vt_paleta(t->par[i + 2] < 256 ? t->par[i + 2] : 255); i += 2; }
            else if (i + 4 < t->npar && t->par[i + 1] == 2) { int r = t->par[i + 2], g = t->par[i + 3], b = t->par[i + 4]; col = (uint32_t)(r & 255) << 16 | (uint32_t)(g & 255) << 8 | (uint32_t)(b & 255); i += 4; }
            else break;
            if (p == 38) t->fg = col; else t->bg = col;
        }
    }
}
static void modo(struct vt *t, int on)
{
    for (int i = 0; i < t->npar; i++) {
        int p = t->par[i];
        if (t->priv == '?') {
            if (p == 1) t->app_cursor = on; else if (p == 6) { t->origen = on; ve_a(t, 0, 0); } else if (p == 7) t->autoajuste = on;
            else if (p == 25) t->cursor_visible = on; else if (p == 2004) t->corchetes = on;
            else if (p == 47 || p == 1047 || p == 1049) {
                if (on == t->en_alt) continue;
                if (p == 1049 && on) { t->sx = t->cx; t->sy = t->cy; }
                t->en_alt = on;
                if (on) for (int f = 0; f < VT_FILAS_MAX; f++) limpia(t, f, 0, VT_COLS_MAX - 1);
                if (p == 1049 && !on) { t->cx = t->sx; t->cy = t->sy; }
                t->vista = 0;
            }
        } else if (!t->priv && p == 4) t->insertar = on;
    }
}
static void csi(struct vt *t, uint8_t fin)
{
    int n = P1(t, 0, 1);
    if (t->inter == ' ' || t->inter == '$' || t->inter == '"' || (t->priv && t->priv != '?' && fin != 'c')) {   /* DECSCUSR y parecidos: nada */
        if (!(t->priv == '>' && fin == 'c')) return;
    }
    switch (fin) {
    case '@': { struct vt_celda *f = C(t, t->cy, 0); if (n > t->cols - t->cx) n = t->cols - t->cx; for (int c = t->cols - 1; c >= t->cx + n; c--) f[c] = f[c - n]; limpia(t, t->cy, t->cx, t->cx + n - 1); break; }
    case 'A': t->cy -= n; if (t->cy < (t->cy + n >= t->arriba ? t->arriba : 0)) t->cy = t->cy + n >= t->arriba ? t->arriba : 0; t->pend_ajuste = 0; break;
    case 'B': case 'e': t->cy += n; if (t->cy > (t->cy - n <= t->abajo ? t->abajo : t->filas - 1)) t->cy = t->cy - n <= t->abajo ? t->abajo : t->filas - 1; t->pend_ajuste = 0; break;
    case 'C': case 'a': t->cx += n; if (t->cx >= t->cols) t->cx = t->cols - 1; t->pend_ajuste = 0; break;
    case 'D': t->cx -= n; if (t->cx < 0) t->cx = 0; t->pend_ajuste = 0; break;
    case 'E': t->cx = 0; t->cy += n; if (t->cy > t->abajo) t->cy = t->abajo; t->pend_ajuste = 0; break;
    case 'F': t->cx = 0; t->cy -= n; if (t->cy < t->arriba) t->cy = t->arriba; t->pend_ajuste = 0; break;
    case 'G': case '`': t->cx = n - 1 < t->cols ? n - 1 : t->cols - 1; t->pend_ajuste = 0; break;
    case 'H': case 'f': ve_a(t, P1(t, 0, 1) - 1, P1(t, 1, 1) - 1); break;
    case 'I': for (int k = 0; k < n; k++) { int c = t->cx + 1; while (c < t->cols - 1 && !t->tabs[c]) c++; t->cx = c < t->cols ? c : t->cols - 1; } break;
    case 'Z': for (int k = 0; k < n; k++) { int c = t->cx - 1; while (c > 0 && !t->tabs[c]) c--; t->cx = c < 0 ? 0 : c; } break;
    case 'J': {
        int m = t->npar ? t->par[0] : 0;
        if (m == 0) { limpia(t, t->cy, t->cx, VT_COLS_MAX - 1); for (int f = t->cy + 1; f < t->filas; f++) limpia(t, f, 0, VT_COLS_MAX - 1); }
        else if (m == 1) { limpia(t, t->cy, 0, t->cx); for (int f = 0; f < t->cy; f++) limpia(t, f, 0, VT_COLS_MAX - 1); }
        else if (m == 2) for (int f = 0; f < t->filas; f++) limpia(t, f, 0, VT_COLS_MAX - 1);
        else if (m == 3 && !t->en_alt) { t->hist_n = 0; t->hist_ini = 0; t->vista = 0; }
        break; }
    case 'K': { int m = t->npar ? t->par[0] : 0; if (m == 0) limpia(t, t->cy, t->cx, VT_COLS_MAX - 1); else if (m == 1) limpia(t, t->cy, 0, t->cx); else limpia(t, t->cy, 0, VT_COLS_MAX - 1); break; }
    case 'L': if (t->cy >= t->arriba && t->cy <= t->abajo) baja(t, t->cy, t->abajo, n); t->cx = 0; break;
    case 'M': if (t->cy >= t->arriba && t->cy <= t->abajo) { for (int k = 0; k < n && k <= t->abajo - t->cy; k++) { for (int f = t->cy; f < t->abajo; f++) copia_fila(t, f, f + 1); limpia(t, t->abajo, 0, VT_COLS_MAX - 1); } } t->cx = 0; break;
    case 'P': { struct vt_celda *f = C(t, t->cy, 0); if (n > t->cols - t->cx) n = t->cols - t->cx; for (int c = t->cx; c < t->cols - n; c++) f[c] = f[c + n]; limpia(t, t->cy, t->cols - n, t->cols - 1); break; }
    case 'S': sube(t, t->arriba, t->abajo, n); break;
    case 'T': if (!t->priv) baja(t, t->arriba, t->abajo, n); break;
    case 'X': limpia(t, t->cy, t->cx, t->cx + n - 1); break;
    case 'b': for (int k = 0; k < n && k < 4096 && t->ultimo; k++) pon(t, t->ultimo); break;
    case 'c': if (t->priv == '>') responde(t, "\033[>0;10;1c"); else if (!t->priv) responde(t, "\033[?62;22c"); break;
    case 'd': ve_a(t, n - 1 - (t->origen ? 0 : 0), t->cx); if (t->origen) {} break;
    case 'g': { int m = t->npar ? t->par[0] : 0; if (m == 0) t->tabs[t->cx] = 0; else if (m == 3) for (int c = 0; c < VT_COLS_MAX; c++) t->tabs[c] = 0; break; }
    case 'h': modo(t, 1); break;
    case 'l': modo(t, 0); break;
    case 'm': if (!t->priv) sgr(t); break;
    case 'n': if (P1(t, 0, 0) == 5) responde(t, "\033[0n"); else if (P1(t, 0, 0) == 6) { char b[32]; int k = 0; b[k++] = 27; b[k++] = '['; num(b, &k, t->cy + 1 - (t->origen ? t->arriba : 0)); b[k++] = ';'; num(b, &k, t->cx + 1); b[k++] = 'R'; b[k] = 0; responde(t, b); } break;
    case 'r': if (!t->priv) { int a = P1(t, 0, 1) - 1, b = P1(t, 1, t->filas) - 1; if (b >= t->filas) b = t->filas - 1; if (a < b) { t->arriba = a; t->abajo = b; ve_a(t, 0, 0); } } break;
    case 's': if (!t->priv) { t->sx = t->cx; t->sy = t->cy; } break;
    case 'u': if (!t->priv) { t->cx = t->sx; t->cy = t->sy; t->pend_ajuste = 0; } break;
    default: break;
    }
    if (t->cy < 0) t->cy = 0;
    if (t->cy >= t->filas) t->cy = t->filas - 1;
}
static void esc(struct vt *t, uint8_t c)
{
    switch (c) {
    case '7': t->sx = t->cx; t->sy = t->cy; t->sfg = t->fg; t->sbg = t->bg; t->sat = t->at; t->sg0 = t->g0; t->sg1 = t->g1; t->sgl = t->gl; break;
    case '8': t->cx = t->sx < t->cols ? t->sx : t->cols - 1; t->cy = t->sy < t->filas ? t->sy : t->filas - 1; t->fg = t->sfg ? t->sfg : VT_DEF; t->bg = t->sbg ? t->sbg : VT_DEF; t->at = t->sat; t->g0 = t->sg0; t->g1 = t->sg1; t->gl = t->sgl; t->pend_ajuste = 0; break;
    case 'D': salto(t); break;
    case 'E': t->cx = 0; salto(t); break;
    case 'M': sube_cursor(t); break;
    case 'H': t->tabs[t->cx] = 1; break;
    case 'c': vt_reinicia(t); break;
    case '=': t->app_teclado = 1; break;
    case '>': t->app_teclado = 0; break;
    }
}
void vt_escribe(struct vt *t, const uint8_t *d, uint32_t n)
{
    enum { E_TEXTO, E_ESC, E_CSI, E_OSC, E_OSC_ESC, E_CHARSET0, E_CHARSET1, E_DCS, E_DCS_ESC, E_HASH };
    for (uint32_t i = 0; i < n; i++) {
        uint8_t c = d[i];
        switch (t->est) {
        case E_TEXTO:
            if (t->u8n) {
                if ((c & 0xC0) == 0x80) { t->u8[t->u8n++] = c; if (t->u8n == t->u8need) { uint32_t cp = t->u8need == 2 ? (uint32_t)(t->u8[0] & 0x1F) << 6 | (t->u8[1] & 0x3F) : t->u8need == 3 ? (uint32_t)(t->u8[0] & 0x0F) << 12 | (uint32_t)(t->u8[1] & 0x3F) << 6 | (t->u8[2] & 0x3F) : (uint32_t)(t->u8[0] & 0x07) << 18 | (uint32_t)(t->u8[1] & 0x3F) << 12 | (uint32_t)(t->u8[2] & 0x3F) << 6 | (t->u8[3] & 0x3F); t->u8n = 0; pon(t, cp > 0x10FFFF ? 0xFFFD : cp); } continue; }
                t->u8n = 0; pon(t, 0xFFFD);
            }
            if (c >= 0xC2 && c <= 0xF4) { t->u8[0] = c; t->u8n = 1; t->u8need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2; continue; }
            if (c >= 0x80) { if (c >= 0xA0) pon(t, c); continue; }
            if (c >= 0x20 && c != 0x7F) { pon(t, c); continue; }
            switch (c) {
            case 7: break;
            case 8: if (t->cx > 0) t->cx--; t->pend_ajuste = 0; break;
            case 9: { int k = t->cx + 1; while (k < t->cols - 1 && !t->tabs[k]) k++; t->cx = k < t->cols ? k : t->cols - 1; break; }
            case 10: case 11: case 12: salto(t); break;
            case 13: t->cx = 0; t->pend_ajuste = 0; break;
            case 14: t->gl = 1; break;
            case 15: t->gl = 0; break;
            case 27: t->est = E_ESC; break;
            default: break;
            }
            break;
        case E_ESC:
            t->est = E_TEXTO;
            if (c == '[') { t->est = E_CSI; t->npar = 0; t->priv = 0; t->inter = 0; for (int k = 0; k < 16; k++) t->par[k] = -1; }
            else if (c == ']') { t->est = E_OSC; t->oscn = 0; }
            else if (c == '(') t->est = E_CHARSET0;
            else if (c == ')') t->est = E_CHARSET1;
            else if (c == 'P' || c == '_' || c == '^' || c == 'X') t->est = E_DCS;
            else if (c == '#') t->est = E_HASH;
            else if (c == '*' || c == '+' || c == '%') t->est = E_CHARSET1 + 100;   /* se ignora el siguiente */
            else esc(t, c);
            break;
        case E_CHARSET0: t->g0 = c == '0'; t->est = E_TEXTO; break;
        case E_CHARSET1: t->g1 = c == '0'; t->est = E_TEXTO; break;
        case E_HASH: t->est = E_TEXTO; break;
        case E_CSI:
            if (c >= '0' && c <= '9') { if (!t->npar) t->npar = 1; int *p = &t->par[t->npar - 1]; if (*p < 0) *p = 0; if (*p < 100000) *p = *p * 10 + (c - '0'); }
            else if (c == ';' || c == ':') { if (!t->npar) t->npar = 1; if (t->npar < 16) t->npar++; }
            else if (c == '?' || c == '>' || c == '<' || c == '=') t->priv = (char)c;
            else if (c >= 0x20 && c <= 0x2F) t->inter = (char)c;
            else if (c >= 0x40 && c <= 0x7E) { t->est = E_TEXTO; csi(t, c); }
            else if (c == 27) t->est = E_ESC;
            else if (c < 0x20) { /* control dentro de CSI: se hace */ if (c == 8 && t->cx > 0) t->cx--; else if (c == 13) t->cx = 0; else if (c == 10) salto(t); }
            else t->est = E_TEXTO;
            break;
        case E_OSC:
            if (c == 7) { t->est = E_TEXTO; goto fin_osc; }
            if (c == 27) { t->est = E_OSC_ESC; break; }
            if (t->oscn + 1 < (int)sizeof t->osc) t->osc[t->oscn++] = (char)c;
            break;
        case E_OSC_ESC: t->est = E_TEXTO;
        fin_osc:
            t->osc[t->oscn] = 0;
            if ((t->osc[0] == '0' || t->osc[0] == '2') && t->osc[1] == ';') { int k = 0; for (const char *s = t->osc + 2; *s && k + 1 < (int)sizeof t->titulo; s++) t->titulo[k++] = (uint8_t)*s < 32 ? ' ' : *s; t->titulo[k] = 0; }
            break;
        case E_DCS: if (c == 27) t->est = E_DCS_ESC; else if (c == 7) t->est = E_TEXTO; break;
        case E_DCS_ESC: t->est = c == '\\' ? E_TEXTO : E_DCS; break;
        default: t->est = E_TEXTO; break;                            /* ESC * x, ESC % x... */
        }
    }
    t->ver++;
}
void vt_tamano(struct vt *t, int cols, int filas)
{
    if (cols < 2) cols = 2;
    if (cols > VT_COLS_MAX) cols = VT_COLS_MAX;
    if (filas < 2) filas = 2;
    if (filas > VT_FILAS_MAX) filas = VT_FILAS_MAX;
    if (cols == t->cols && filas == t->filas) return;
    /* si la ventana pierde filas y el cursor queda fuera, lo de arriba se va al historial */
    if (filas < t->filas && t->cy >= filas) { int k = t->cy - filas + 1; t->arriba = 0; t->abajo = t->filas - 1; sube(t, 0, t->filas - 1, k); t->cy -= k; }
    for (int f = 0; f < VT_FILAS_MAX; f++) { if (f >= filas) { limpia(t, f, 0, VT_COLS_MAX - 1); } else if (cols < t->cols || f >= t->filas) {} }
    for (int f = 0; f < filas; f++) for (int c = cols; c < VT_COLS_MAX; c++) *C(t, f, c) = vacia(t);
    t->cols = cols; t->filas = filas;
    t->arriba = 0; t->abajo = filas - 1;
    if (t->cx >= cols) t->cx = cols - 1;
    if (t->cy >= filas) t->cy = filas - 1;
    t->pend_ajuste = 0; t->ver++;
}
const struct vt_celda *vt_celda(const struct vt *t, int fila, int col)
{
    static struct vt_celda nada = { ' ', VT_DEF, VT_DEF, 0 };
    if (fila < 0 || col < 0 || col >= VT_COLS_MAX) return &nada;
    if (t->vista && !t->en_alt) {
        int h = fila - t->vista;                                     /* < 0: del historial */
        if (h < 0) {
            int idx = t->hist_n + h; if (idx < 0) return &nada;
            int i = (t->hist_ini + idx) % VT_HIST;
            if (col >= t->hist_cols[i]) return &nada;
            return &t->hist[(unsigned long)i * VT_COLS_MAX + col];
        }
        fila = h;
    }
    if (fila >= t->filas || col >= t->cols) return &nada;
    return &(t->en_alt ? t->alt : t->pant)[fila * VT_COLS_MAX + col];
}
int vt_tecla(const struct vt *t, int c, int ctrl, int shift, char *o, int cap)
{
    const char *s = 0; char b[8];
    (void)shift;
    if (cap < 8) return 0;
    if (ctrl) {
        if (c >= 'a' && c <= 'z') c -= 96;
        else if (c >= 'A' && c <= 'Z') c -= 64;
        if (c == ' ' || c == '@' || c == '2') c = 0;
        if (c >= 0 && c < 32) { o[0] = (char)c; return 1; }
        if (c == 31 || c == '/') { o[0] = 31; return 1; }
    }
    switch (c) {
    case 16: s = t->app_cursor ? "\033OA" : "\033[A"; break;
    case 14: s = t->app_cursor ? "\033OB" : "\033[B"; break;
    case 6:  s = t->app_cursor ? "\033OC" : "\033[C"; break;
    case 2:  s = t->app_cursor ? "\033OD" : "\033[D"; break;
    case 1:  s = t->app_cursor ? "\033OH" : "\033[H"; break;
    case 5:  s = t->app_cursor ? "\033OF" : "\033[F"; break;
    case 28: s = "\033[5~"; break;
    case 29: s = "\033[6~"; break;
    case 4:  s = "\033[3~"; break;
    case 8: case 127: b[0] = 0x7F; b[1] = 0; s = b; break;
    case 13: case 10: s = "\r"; break;
    case 9:  s = "\t"; break;
    case 27: s = "\033"; break;
    default:
        if (c >= 32 || c < 0 || c >= 0x80) { o[0] = (char)c; return 1; }
        o[0] = (char)c; return 1;
    }
    int k = 0; while (s[k] && k < cap) { o[k] = s[k]; k++; }
    return k;
}
uint32_t vt_texto(const struct vt *t, int f0, int c0, int f1, int c1, char *o, uint32_t cap)
{
    uint32_t k = 0;
    if (f0 > f1 || (f0 == f1 && c0 > c1)) { int a = f0, b = c0; f0 = f1; c0 = c1; f1 = a; c1 = b; }
    for (int f = f0; f <= f1; f++) {
        int a = f == f0 ? c0 : 0, b = f == f1 ? c1 : t->cols - 1;
        uint32_t ini = k, ultimo = k;
        for (int c = a; c <= b; c++) {
            uint32_t cp = vt_celda(t, f, c)->cp;
            if (!cp) continue;
            if (cp < 0x80) { if (k + 1 < cap) o[k++] = (char)cp; }
            else if (cp < 0x800) { if (k + 2 < cap) { o[k++] = (char)(0xC0 | cp >> 6); o[k++] = (char)(0x80 | (cp & 63)); } }
            else if (cp < 0x10000) { if (k + 3 < cap) { o[k++] = (char)(0xE0 | cp >> 12); o[k++] = (char)(0x80 | (cp >> 6 & 63)); o[k++] = (char)(0x80 | (cp & 63)); } }
            else if (k + 4 < cap) { o[k++] = (char)(0xF0 | cp >> 18); o[k++] = (char)(0x80 | (cp >> 12 & 63)); o[k++] = (char)(0x80 | (cp >> 6 & 63)); o[k++] = (char)(0x80 | (cp & 63)); }
            if (cp != ' ') ultimo = k;
        }
        (void)ini; k = ultimo;
        if (f < f1 && k + 1 < cap) o[k++] = '\n';
    }
    if (cap) o[k < cap ? k : cap - 1] = 0;
    return k;
}
