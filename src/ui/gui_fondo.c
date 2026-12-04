/* gui_fondo.c: SOMA_501_FONDO: fondo de pantalla del escritorio.
 * NO se compila por separado: lo incluye src/ui/gui.c despues de gui_pantalla.c.
 *
 * El escritorio era negro. Ahora se puede elegir un fondo: seis dibujados por SOMA al tamano exacto de la pantalla (Aurora,
 * Atardecer, Oceano, Nebulosa, Bosque, Grafito; sin archivos: se calculan) o cualquier imagen JPEG/PNG (se ajusta llenando la
 * pantalla, sin deformarla). Se elige en el panel de SOMA > «Fondo de pantalla» (una tarjeta con las miniaturas: los dibujados y
 * las imagenes de la carpeta Imagenes) o con «escritorio fondo aurora|ninguno|/ruta/imagen.jpg». Se guarda en /etc/escritorio.conf
 * («FONDO ...») y se rehace si cambia la resolucion. El dibujo del escritorio repone el fondo con fb_clear_fondo /
 * fb_clear_changed_fondo (fb.c), igual de barato que borrar en negro. */

#include "web_img.h"
static uint32_t *hz_fondo_buf; static uint32_t hz_fondo_bw, hz_fondo_bh;   /* la imagen puesta (0 = negro) */
static char hz_fondo_hecho[200];                                           /* para que spec y que tamano se hizo */
static volatile int hz_fondo_hay_pedido; static char hz_fondo_pedido[200];  /* "escritorio fondo ..." desde otro hilo */
static char hz_fondo_aviso[160];
static volatile int hz_tema_pedido = -1;                                    /* SOMA_502_TEMA: «escritorio tema claro|oscuro» */
void gui_tema_pide(int claro);
void gui_tema_pide(int claro) { hz_tema_pedido = claro ? 1 : 0; }
int gui_tema_claro(void);
int gui_tema_claro(void) { return hz_tema_claro; }
static int hz_fondo_activo(void) { return hz_fondo_buf != 0; }
static void hz_put_c(char *d, uint32_t cap, const char *s) { uint32_t k = 0; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } if (cap) d[k] = 0; }

enum { FD_NINGUNO = 0, FD_AURORA, FD_ATARDECER, FD_OCEANO, FD_NEBULOSA, FD_BOSQUE, FD_GRAFITO, FD_N };
static const char *const fd_id[FD_N] = { "ninguno", "aurora", "atardecer", "oceano", "nebulosa", "bosque", "grafito" };
static const char *const fd_nombre[FD_N] = { "Negro", "Aurora", "Atardecer", "Oc\303\251ano", "Nebulosa", "Bosque", "Grafito" };

static int fd_eq(const char *a, const char *b) { while (*a && *b && (*a | 32) == (*b | 32)) { a++; b++; } return !*a && !*b; }
static int fd_de(const char *spec) { for (int i = 0; i < FD_N; ++i) if (fd_eq(spec, fd_id[i])) return i; return -1; }
static uint32_t fd_mez(uint32_t a, uint32_t b, int32_t t)                 /* t 0..256 */
{
    if (t < 0) t = 0;
    if (t > 256) t = 256;
    uint32_t r = (((a >> 16) & 255) * (uint32_t)(256 - t) + ((b >> 16) & 255) * (uint32_t)t) >> 8;
    uint32_t g = (((a >> 8) & 255) * (uint32_t)(256 - t) + ((b >> 8) & 255) * (uint32_t)t) >> 8;
    uint32_t c = ((a & 255) * (uint32_t)(256 - t) + (b & 255) * (uint32_t)t) >> 8;
    return (r << 16) | (g << 8) | c;
}
static uint32_t fd_suma(uint32_t a, uint32_t b, int32_t k)                /* a + b*k/256, saturando */
{
    if (k <= 0) return a;
    uint32_t r = ((a >> 16) & 255) + (((b >> 16) & 255) * (uint32_t)k >> 8), g = ((a >> 8) & 255) + (((b >> 8) & 255) * (uint32_t)k >> 8), c = (a & 255) + ((b & 255) * (uint32_t)k >> 8);
    return ((r > 255 ? 255 : r) << 16) | ((g > 255 ? 255 : g) << 8) | (c > 255 ? 255 : c);
}
static uint32_t fd_hash(uint32_t x, uint32_t y) { uint32_t h = x * 374761393u + y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static int32_t fd_sin(int32_t a) { return her_sn((uint32_t)a & 1023u); }   /* -1024..1024, vuelta = 1024 */
/* campana suave: 256 en el centro, 0 a distancia r (d y r en las mismas unidades) */
static int32_t fd_campana(int32_t d, int32_t r) { if (d < 0) d = -d; if (d >= r) return 0; int32_t q = 256 - d * 256 / r; return q * q / 256; }

/* un fondo dibujado, a w x h (el de la pantalla o una miniatura) */
static void fd_dibuja(int id, uint32_t *px, int32_t w, int32_t h)
{
    for (int32_t y = 0; y < h; ++y) {
        int32_t ty = y * 256 / (h > 1 ? h - 1 : 1);
        for (int32_t x = 0; x < w; ++x) {
            int32_t tx = x * 256 / (w > 1 ? w - 1 : 1);
            uint32_t c = 0;
            switch (id) {
            case FD_AURORA: {
                c = fd_mez(0x040814u, 0x0B1E36u, ty);
                int32_t cy = h * 36 / 100 + fd_sin(tx * 3) * h / 1024 / 10 + fd_sin(tx * 7 + 200) * h / 1024 / 30;
                c = fd_suma(c, 0x22D3A0u, fd_campana(y - cy, h / 9) * (180 + fd_sin(tx * 5) / 8) / 256);
                int32_t cy2 = h * 26 / 100 + fd_sin(tx * 2 + 300) * h / 1024 / 12;
                c = fd_suma(c, 0x6D5BD0u, fd_campana(y - cy2, h / 14) * 120 / 256);
                if (y < h * 70 / 100 && (fd_hash((uint32_t)x, (uint32_t)y) & 2047u) == 0) c = fd_suma(c, 0xFFFFFFu, 150);
                break; }
            case FD_ATARDECER: {
                c = ty < 150 ? fd_mez(0x1B1036u, 0x7A2E5Fu, ty * 256 / 150) : fd_mez(0x7A2E5Fu, 0xF2994Au, (ty - 150) * 256 / 106);
                int32_t sx = w * 68 / 100, sy = h * 60 / 100, dx = x - sx, dy = y - sy, r = h / 9;
                int32_t d2 = dx * dx + dy * dy;
                if (d2 < r * r) c = fd_mez(c, 0xFFD9A0u, 230);
                else c = fd_suma(c, 0xFF9E5Eu, fd_campana(d2 / (r > 0 ? r : 1), r * 5) * 120 / 256);
                int32_t m1 = h * 74 / 100 + fd_sin(tx * 2) * h / 1024 / 14, m2 = h * 82 / 100 + fd_sin(tx * 3 + 500) * h / 1024 / 18;
                if (y > m2) c = 0x1A0F24u; else if (y > m1) c = 0x2C1838u;
                break; }
            case FD_OCEANO: {
                c = fd_mez(0x0A3D62u, 0x020A1Cu, ty);                       /* claro arriba (la superficie), hondo abajo */
                int32_t rayo = fd_campana(x - (w * 30 / 100 + y * 40 / 100), w / 14) + fd_campana(x - (w * 62 / 100 + y * 25 / 100), w / 20) / 2;
                c = fd_suma(c, 0x7DD3FCu, rayo * (256 - ty) / 256 * 50 / 256);   /* luz que entra desde arriba */
                int32_t v = fd_sin(y * 1024 * 11 / (h > 0 ? h : 1) + fd_sin(tx * 3) / 5 + fd_sin(tx * 7 + 300) / 12);
                if (v > 880) c = fd_suma(c, 0x38BDF8u, (v - 880) * (256 - ty) / 256 * 40 / 144);   /* ondas suaves */
                break; }
            case FD_NEBULOSA: {
                c = 0x07060Fu;
                int32_t d1x = x - w * 30 / 100, d1y = y - h * 40 / 100, d2x = x - w * 68 / 100, d2y = y - h * 58 / 100, d3x = x - w * 52 / 100, d3y = y - h * 30 / 100;
                int32_t s = h / 3;
                c = fd_suma(c, 0x7C3AEDu, fd_campana((d1x * d1x + d1y * d1y) / (s > 0 ? s : 1), s) * 200 / 256);
                c = fd_suma(c, 0x2563EBu, fd_campana((d2x * d2x + d2y * d2y) / (s > 0 ? s : 1), s) * 170 / 256);
                c = fd_suma(c, 0xDB2777u, fd_campana((d3x * d3x + d3y * d3y) / (s / 2 > 0 ? s / 2 : 1), s / 2) * 110 / 256);
                uint32_t hs = fd_hash((uint32_t)x, (uint32_t)y);
                if ((hs & 1023u) == 0) c = fd_suma(c, 0xFFFFFFu, 120 + (int32_t)(hs >> 24) / 2);
                break; }
            case FD_BOSQUE: {
                c = fd_mez(0x0E2A2Eu, 0x5C8A7Au, 256 - ty);
                c = fd_mez(c, 0xCDE7D8u, fd_campana(y - h * 45 / 100, h / 5) / 3);
                int32_t m1 = h * 50 / 100 + fd_sin(tx * 3) * h / 1024 / 10, m2 = h * 62 / 100 + fd_sin(tx * 5 + 300) * h / 1024 / 14, m3 = h * 76 / 100 + fd_sin(tx * 9 + 100) * h / 1024 / 22;
                if (y > m3) c = 0x0A1A17u; else if (y > m2) c = 0x143029u; else if (y > m1) c = 0x2A4C42u;
                break; }
            case FD_GRAFITO: {
                int32_t dx = x - w / 2, dy = y - h * 45 / 100, s = w > h ? w : h;
                int32_t d = (dx * dx + dy * dy) / (s > 0 ? s : 1);
                c = fd_mez(0x1A2233u, 0x07090Fu, d * 256 / (s / 2 > 0 ? s / 2 : 1));
                if (((fd_hash((uint32_t)x, (uint32_t)y) >> 7) & 31u) == 0) c = fd_suma(c, 0x10141Cu, 80);
                break; }
            default: c = 0; break;
            }
            px[y * w + x] = c;
        }
    }
}
/* una imagen a w x h llenando (recorta lo que sobra, sin deformar). 0 = bien */
static int fd_imagen(const char *ruta, uint32_t *px, int32_t w, int32_t h, char *err, uint32_t ecap)
{
    uint32_t n = 0; char *d = vfs_read_alloc(ruta, &n);
    if (!d || !n) { if (d) kfree(d); hz_put_c(err, ecap, "No encuentro la imagen"); return -1; }
    struct wimg im; memset(&im, 0, sizeof im);
    int r = wi_decode_fit((const uint8_t *)d, n, &im, w, h);
    kfree(d);
    if (r != 0 || !im.px || im.w <= 0 || im.h <= 0) { wi_free(&im); hz_put_c(err, ecap, "No se puede leer esa imagen (JPEG o PNG)"); return -1; }
    int64_t sx = (int64_t)im.w * 65536 / w, sy = (int64_t)im.h * 65536 / h, s = sx < sy ? sx : sy;   /* llenar */
    int64_t ox = ((int64_t)im.w * 65536 - s * w) / 2, oy = ((int64_t)im.h * 65536 - s * h) / 2;
    for (int32_t y = 0; y < h; ++y) {
        int32_t iy = (int32_t)((oy + s * y) >> 16); if (iy >= im.h) iy = im.h - 1;
        for (int32_t x = 0; x < w; ++x) {
            int32_t ix = (int32_t)((ox + s * x) >> 16); if (ix >= im.w) ix = im.w - 1;
            px[y * w + x] = im.px[iy * im.w + ix] & 0x00FFFFFFu;
        }
    }
    wi_free(&im);
    return 0;
}
/* rehace el fondo si cambio lo elegido o la resolucion (hilo de la GUI). 1 = hay que repintar */
static int hz_fondo_tick(uint32_t W, uint32_t H)
{
    if (hz_tema_pedido >= 0) {                                              /* SOMA_502_TEMA */
        int t = hz_tema_pedido; hz_tema_pedido = -1;
        if (t != hz_tema_claro) { hz_tema_claro = t; her_desk_save(); return 1; }
    }
    if (hz_fondo_hay_pedido) {
        uint32_t k = 0; while (hz_fondo_pedido[k] && k + 1 < sizeof hz_fondo_spec) { hz_fondo_spec[k] = hz_fondo_pedido[k]; k++; }
        hz_fondo_spec[k] = 0; hz_fondo_hay_pedido = 0;
        her_desk_save();
    }
    int igual = hz_fondo_bw == W && hz_fondo_bh == H && fd_eq(hz_fondo_hecho, hz_fondo_spec);
    if (igual || !W || !H) return 0;
    int id = fd_de(hz_fondo_spec);
    hz_fondo_aviso[0] = 0;
    { uint32_t k = 0; while (hz_fondo_spec[k] && k + 1 < sizeof hz_fondo_hecho) { hz_fondo_hecho[k] = hz_fondo_spec[k]; k++; } hz_fondo_hecho[k] = 0; }
    hz_fondo_bw = W; hz_fondo_bh = H;
    fb_fondo_pon(0, 0, 0);
    if (id == FD_NINGUNO) { if (hz_fondo_buf) { kfree(hz_fondo_buf); hz_fondo_buf = 0; } return 1; }
    uint32_t *nb = (uint32_t *)kmalloc((size_t)W * H * 4u);
    if (!nb) { hz_put_c(hz_fondo_aviso, sizeof hz_fondo_aviso, "No hay memoria para el fondo de pantalla"); return 1; }
    int ok = 1;
    if (id > 0) fd_dibuja(id, nb, (int32_t)W, (int32_t)H);
    else ok = fd_imagen(hz_fondo_spec, nb, (int32_t)W, (int32_t)H, hz_fondo_aviso, sizeof hz_fondo_aviso) == 0;
    if (hz_fondo_buf) kfree(hz_fondo_buf);
    hz_fondo_buf = ok ? nb : 0;
    if (!ok) { kfree(nb); clip_toast_ms(hz_fondo_aviso, 5000u); }
    fb_fondo_pon(hz_fondo_buf, W, H);
    return 1;
}
/* «escritorio fondo X» (desde cualquier hilo) */
void gui_fondo_pide(const char *spec);
void gui_fondo_pide(const char *spec)
{
    uint32_t k = 0; while (spec && spec[k] && k + 1 < sizeof hz_fondo_pedido) { hz_fondo_pedido[k] = spec[k]; k++; }
    hz_fondo_pedido[k] = 0;
    if (!k) { const char *n = "ninguno"; while (n[k]) { hz_fondo_pedido[k] = n[k]; k++; } hz_fondo_pedido[k] = 0; }
    __sync_synchronize(); hz_fondo_hay_pedido = 1;
}
const char *gui_fondo_actual(void);
const char *gui_fondo_actual(void) { return hz_fondo_spec; }

/* ---- la tarjeta para elegir (panel de SOMA > «Fondo de pantalla», o clic derecho en el escritorio vacio) ---- */
#define FD_TW 176
#define FD_TH 99
#define FD_IMG_MAX 6
struct fd_sel {
    uint32_t *mini[FD_N + FD_IMG_MAX]; int n; char ruta[FD_N + FD_IMG_MAX][160]; char nom[FD_N + FD_IMG_MAX][48];
    struct hz_rect r[FD_N + FD_IMG_MAX], caja, cerrar, tema[2]; int sel, hecho;   /* SOMA_502_TEMA: tema[0] oscuro, tema[1] claro */
};
static void fd_sel_libera(struct fd_sel *S) { for (int i = 0; i < S->n; ++i) if (S->mini[i]) { kfree(S->mini[i]); S->mini[i] = 0; } S->n = 0; }
static void fd_sel_carga(struct fd_sel *S)
{
    S->n = 0;
    for (int i = 0; i < FD_N; ++i) {
        uint32_t *m = (uint32_t *)kmalloc(FD_TW * FD_TH * 4u);
        if (m) fd_dibuja(i, m, FD_TW, FD_TH);
        S->mini[S->n] = m; hz_put_c(S->ruta[S->n], sizeof S->ruta[0], fd_id[i]); hz_put_c(S->nom[S->n], sizeof S->nom[0], fd_nombre[i]); S->n++;
    }
    char dir[120]; dir[0] = 0; (void)acceso_carpeta(ACC_IMAGENES, dir, sizeof dir);
    if (!dir[0]) return;
    char *raw = (char *)kmalloc(16384); if (!raw) return;
    int len = vfs_format_list_ext(1, dir, raw, 16383); if (len < 0) len = 0; raw[len] = 0;
    const char *p = raw; if (p[0] == 'A' && p[1] == 'r') { while (*p && *p != ':') p++; if (*p) p++; }
    uint32_t dl = 0; while (dir[dl]) dl++;
    while (*p && S->n < FD_N + FD_IMG_MAX) {
        while (*p == ' ' || *p == ',') p++;
        char e[160]; uint32_t k = 0; while (*p && *p != ',') { if (k + 1 < sizeof e) e[k++] = *p; p++; }
        while (k && e[k - 1] == ' ') k--;
        e[k] = 0;
        if (k < 5) continue;
        int ext = 0; { const char *x = e + k; while (x > e && x[-1] != '.') x--; ext = fd_eq(x, "jpg") || fd_eq(x, "jpeg") || fd_eq(x, "png"); }
        if (!ext) continue;
        const char *base = e; for (const char *s = e; *s; ++s) if (*s == '/') base = s + 1;
        if (base[0] == '.') continue;
        uint32_t *m = (uint32_t *)kmalloc(FD_TW * FD_TH * 4u);
        char err[80];
        if (m && fd_imagen(e, m, FD_TW, FD_TH, err, sizeof err) != 0) { kfree(m); m = 0; }
        if (!m) continue;
        S->mini[S->n] = m; hz_put_c(S->ruta[S->n], sizeof S->ruta[0], e); hz_put_c(S->nom[S->n], sizeof S->nom[0], base); S->n++;
    }
    kfree(raw);
}
static void fd_sel_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct fd_sel *S = (struct fd_sel *)ctx;
    int cols = 4, filas = (S->n + cols - 1) / cols;
    int32_t gap = 16, cw = cols * FD_TW + (cols - 1) * gap + 48, ch = 92 + filas * (FD_TH + 36) + 40;
    struct hz_rect c = { ((int32_t)W - cw) / 2, ((int32_t)H - ch) / 2, cw, ch };
    if (c.y < 20) c.y = 20;
    S->caja = c;
    { struct hz_rect z = { c.x - 4, c.y - 4, c.w + 8, c.h + 8 }; hz_modal_zona = z; }   /* SOMA_504_APARIENCIA: solo se repinta la tarjeta */
    fb_fill_rrect_aa(c.x, c.y, c.w, c.h, 18, 0xF8111827u);
    fb_stroke_rrect_aa(c.x, c.y, c.w, c.h, 18, 0xFF3B5A8Cu);
    si_text(c.x + 24, c.y + 16, 28, "Apariencia", 18, 0x00FFFFFFu, 1);
    {   /* SOMA_502_TEMA: Oscuro | Claro */
        static const char *const tn[2] = { "Oscuro (noche)", "Claro (d\303\255a)" };
        int32_t bw = 150, bx = c.x + c.w - 60 - 2 * bw - 8;
        for (int k = 0; k < 2; ++k) {
            struct hz_rect b = { bx + k * (bw + 8), c.y + 16, bw, 32 };
            S->tema[k] = b;
            int on = (k == 1) == (hz_tema_claro != 0), hov = hz_dentro(b, mouse_x, mouse_y);
            fb_fill_rrect_aa(b.x, b.y, b.w, b.h, 16, on ? 0xFF2563EBu : hov ? 0xFF1F2C4Du : 0xFF151E33u);
            if (!on) fb_stroke_rrect_aa(b.x, b.y, b.w, b.h, 16, 0xFF2E4673u);
            si_text_c(b.x, b.y, b.w, b.h, tn[k], 13, on ? 0x00FFFFFFu : 0x00CFDAEAu, on);
        }
    }
    si_text(c.x + 24, c.y + 44, 22, "Los dibuja SOMA a tu resoluci\303\263n, o elige una imagen de tu carpeta Im\303\241genes.", 13, 0x008FA3C6u, 0);
    struct hz_rect x = { c.x + c.w - 44, c.y + 14, 30, 30 }; S->cerrar = x;
    si_icon(SI_CLOSE, x.x + 15, x.y + 15, 14, hz_dentro(x, mouse_x, mouse_y) ? 0x00FFFFFFu : 0x00AFC2E0u);
    for (int i = 0; i < S->n; ++i) {
        struct hz_rect t = { c.x + 24 + (i % cols) * (FD_TW + gap), c.y + 80 + (i / cols) * (FD_TH + 36), FD_TW, FD_TH };
        S->r[i] = t;
        int actual = fd_eq(S->ruta[i], hz_fondo_spec), hov = hz_dentro(t, mouse_x, mouse_y) || i == S->sel;
        if (S->mini[i]) fb_blit(t.x, t.y, S->mini[i], FD_TW, FD_TH, FD_TW);
        if (actual || hov) fb_stroke_rrect_aa(t.x - 3, t.y - 3, t.w + 6, t.h + 6, 8, actual ? 0xFF38BDF8u : 0xFF64748Bu);
        if (actual) fb_stroke_rrect_aa(t.x - 2, t.y - 2, t.w + 4, t.h + 4, 7, 0xFF38BDF8u);
        si_text_fit(t.x, t.y + t.h + 4, 24, S->nom[i], t.w, 13, actual ? 0x0038BDF8u : 0x00CFDAEAu, actual);
    }
    si_text(c.x + 24, c.y + c.h - 34, 22, "Clic o Intro para ponerlo \302\267 Esc cerrar \302\267 tambi\303\251n: escritorio fondo /ruta/imagen.jpg", 12, 0x006F7F9Fu, 0);
}
static int fd_sel_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    (void)W; (void)H;
    struct fd_sel *S = (struct fd_sel *)ctx;
    if (!hz_dentro(S->caja, mx, my) || hz_dentro(S->cerrar, mx, my)) return 1;
    for (int k = 0; k < 2; ++k) if (hz_dentro(S->tema[k], mx, my)) { gui_tema_pide(k); S->hecho = 1; return 1; }   /* SOMA_502_TEMA; SOMA_504: se aplica ya */
    for (int i = 0; i < S->n; ++i) if (hz_dentro(S->r[i], mx, my)) { S->sel = i; gui_fondo_pide(S->ruta[i]); S->hecho = 1; return 1; }   /* SOMA_504: se aplica ya */
    return 0;
}
static int fd_sel_tec(void *ctx, char c)
{
    struct fd_sel *S = (struct fd_sel *)ctx;
    if (c == 27) return 1;
    if (c == '\r' || c == '\n') { if (S->sel >= 0 && S->sel < S->n) { gui_fondo_pide(S->ruta[S->sel]); S->hecho = 1; return 1; } return 0; }
    int d = c == 16 ? -4 : c == 14 ? 4 : c == 2 ? -1 : c == 6 ? 1 : c == '\t' ? 1 : 0;   /* flechas: 16 arriba, 14 abajo, 2 izquierda, 6 derecha */
    if (d) { S->sel += d; if (S->sel < 0) S->sel = 0; if (S->sel >= S->n) S->sel = S->n - 1; }
    return 0;
}
static void hz_fondo_elige(void)
{
    static struct fd_sel S;
    fd_sel_carga(&S);
    S.sel = 0; for (int i = 0; i < S.n; ++i) if (fd_eq(S.ruta[i], hz_fondo_spec)) S.sel = i;
    S.hecho = 0;
    for (;;) {                                               /* al elegir uno se pone enseguida y la tarjeta sigue (para comparar) */
        hz_modal(&S, 1, fd_sel_dib, fd_sel_cli, fd_sel_tec);
        if (!S.hecho) break;
        S.hecho = 0;
        if (hz_fondo_tick(fb_get_width(), fb_get_height())) { her_refresh_all(); fb_present(); }   /* SOMA_504: el escritorio, ya cambiado; la tarjeta vuelve encima */
    }
    fd_sel_libera(&S);
}
