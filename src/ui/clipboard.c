#include "clipboard.h"
#include "fb.h"
#include "gui_font.h"
#include "mem.h"
#include "idt.h"
#include "sysicon.h"        /* SOMA_500_OSD: texto e iconos vectoriales */

/* SOMA_PARCHE_PORTAPAPELES */

struct clip_ent {
    int       kind;          /* CLIP_NONE = hueco libre */
    char     *text;          /* texto o ruta (terminado en 0) */
    uint32_t  len;
    uint32_t *px;
    int       w, h;
    int       cut;
};

static struct clip_ent hist[CLIP_HIST_MAX];     /* hist[0] = el mas reciente */
static uint32_t g_seq = 1;
static char     g_toast[128];
static uint64_t g_toast_until;
static int      g_ov_open, g_ov_sel;
static int      g_ov_dirty;                      /* hay que borrar pantalla al cerrar */

static uint32_t cstrlen(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }

static void ent_free(struct clip_ent *e)
{
    if (e->text) kfree(e->text);
    if (e->px) kfree(e->px);
    e->text = 0; e->px = 0; e->len = 0; e->w = e->h = 0; e->kind = CLIP_NONE; e->cut = 0;
}

/* Memoria total que ocupa el historial: si se pasa de ~12 MiB se descartan los mas antiguos */
static uint32_t hist_bytes(void)
{
    uint32_t t = 0;
    for (int i = 0; i < CLIP_HIST_MAX; i++) { t += hist[i].len; if (hist[i].px) t += (uint32_t)hist[i].w * (uint32_t)hist[i].h * 4u; }
    return t;
}

static void hist_remove(int idx)
{
    if (idx < 0 || idx >= CLIP_HIST_MAX) return;
    ent_free(&hist[idx]);
    for (int i = idx; i + 1 < CLIP_HIST_MAX; i++) hist[i] = hist[i + 1];
    hist[CLIP_HIST_MAX - 1].kind = CLIP_NONE; hist[CLIP_HIST_MAX - 1].text = 0; hist[CLIP_HIST_MAX - 1].px = 0;
    hist[CLIP_HIST_MAX - 1].len = 0; hist[CLIP_HIST_MAX - 1].w = hist[CLIP_HIST_MAX - 1].h = 0; hist[CLIP_HIST_MAX - 1].cut = 0;
}

/* Hace hueco en la posicion 0 (el ultimo hueco se pierde y se libera) */
static void hist_push_front(struct clip_ent *e)
{
    ent_free(&hist[CLIP_HIST_MAX - 1]);
    for (int i = CLIP_HIST_MAX - 1; i > 0; i--) hist[i] = hist[i - 1];
    hist[0] = *e;
    while (hist_bytes() > (12u << 20)) {
        int last = -1;
        for (int i = CLIP_HIST_MAX - 1; i > 0; i--) if (hist[i].kind != CLIP_NONE) { last = i; break; }
        if (last < 0) break;
        hist_remove(last);
    }
    g_seq++;
}

int clip_kind(void) { return hist[0].kind; }
uint32_t clip_seq(void) { return g_seq; }

int clip_set_text(const char *s, uint32_t n)
{
    if (!s) return -1;
    if (n == 0) n = cstrlen(s);
    if (n == 0) return -1;
    if (n > CLIP_TEXT_MAX) n = CLIP_TEXT_MAX;
    /* no repetir el mismo texto dos veces seguidas */
    if (hist[0].kind == CLIP_TEXT && hist[0].len == n) {
        uint32_t i = 0; while (i < n && hist[0].text[i] == s[i]) i++;
        if (i == n) return 0;
    }
    struct clip_ent e; memset(&e, 0, sizeof e);
    e.text = (char *)kmalloc(n + 1); if (!e.text) return -1;
    memcpy(e.text, s, n); e.text[n] = 0; e.len = n; e.kind = CLIP_TEXT;
    hist_push_front(&e);
    return 0;
}

int clip_set_file(const char *path, int is_cut)
{
    uint32_t n = cstrlen(path);
    if (n == 0 || n > CLIP_FILE_MAX) return -1;                         /* SOMA_763: varias rutas, una por linea (antes 200 bytes) */
    struct clip_ent e; memset(&e, 0, sizeof e);
    e.text = (char *)kmalloc(n + 1); if (!e.text) return -1;
    memcpy(e.text, path, n); e.text[n] = 0; e.len = n; e.kind = CLIP_FILE; e.cut = is_cut ? 1 : 0;
    hist_push_front(&e);
    return 0;
}

int clip_set_image(const uint32_t *px, int w, int h)
{
    if (!px || w <= 0 || h <= 0) return -1;
    if ((uint32_t)w * (uint32_t)h > CLIP_IMG_MAX_PIX) return -2;
    struct clip_ent e; memset(&e, 0, sizeof e);
    uint32_t bytes = (uint32_t)w * (uint32_t)h * 4u;
    e.px = (uint32_t *)kmalloc(bytes); if (!e.px) return -1;
    for (uint32_t i = 0; i < (uint32_t)w * (uint32_t)h; i++) e.px[i] = px[i] & 0x00FFFFFFu;   /* sin canal alfa */
    e.w = w; e.h = h; e.kind = CLIP_IMAGE;
    hist_push_front(&e);
    return 0;
}

const char *clip_text(uint32_t *n)
{
    if (hist[0].kind == CLIP_TEXT || hist[0].kind == CLIP_FILE) { if (n) *n = hist[0].len; return hist[0].text; }
    /* si lo ultimo es una imagen, el texto mas reciente sigue estando disponible */
    for (int i = 1; i < CLIP_HIST_MAX; i++) if (hist[i].kind == CLIP_TEXT) { if (n) *n = hist[i].len; return hist[i].text; }
    if (n) *n = 0;
    return 0;
}

const uint32_t *clip_image(int *w, int *h)
{
    if (hist[0].kind != CLIP_IMAGE) {
        if (w) *w = 0;
        if (h) *h = 0;
        return 0;
    }
    if (w) *w = hist[0].w;
    if (h) *h = hist[0].h;
    return hist[0].px;
}

int clip_file_is_cut(void) { return hist[0].kind == CLIP_FILE && hist[0].cut; }
void clip_file_done(void) { if (hist[0].kind == CLIP_FILE) hist[0].cut = 0; }

void clip_clear(void)
{
    for (int i = 0; i < CLIP_HIST_MAX; i++) ent_free(&hist[i]);
    g_seq++;
}

int clip_image_to_bmp(uint8_t *out, uint32_t max)
{
    if (hist[0].kind != CLIP_IMAGE) return -1;
    uint32_t w = (uint32_t)hist[0].w, h = (uint32_t)hist[0].h, stride = (w * 3u + 3u) & ~3u, total = 54u + stride * h;
    if (total > max) return -2;
    memset(out, 0, 54);
    out[0] = 'B'; out[1] = 'M';
    out[2] = (uint8_t)total; out[3] = (uint8_t)(total >> 8); out[4] = (uint8_t)(total >> 16); out[5] = (uint8_t)(total >> 24);
    out[10] = 54; out[14] = 40;
    out[18] = (uint8_t)w; out[19] = (uint8_t)(w >> 8); out[20] = (uint8_t)(w >> 16); out[21] = (uint8_t)(w >> 24);
    out[22] = (uint8_t)h; out[23] = (uint8_t)(h >> 8); out[24] = (uint8_t)(h >> 16); out[25] = (uint8_t)(h >> 24);
    out[26] = 1; out[28] = 24;
    uint32_t sz = stride * h; out[34] = (uint8_t)sz; out[35] = (uint8_t)(sz >> 8); out[36] = (uint8_t)(sz >> 16); out[37] = (uint8_t)(sz >> 24);
    for (uint32_t y = 0; y < h; y++) {
        uint8_t *row = out + 54 + (h - 1 - y) * stride;
        for (uint32_t x = 0; x < w; x++) {
            uint32_t p = hist[0].px[y * w + x];
            row[x * 3] = (uint8_t)p; row[x * 3 + 1] = (uint8_t)(p >> 8); row[x * 3 + 2] = (uint8_t)(p >> 16);
        }
        for (uint32_t x = w * 3u; x < stride; x++) row[x] = 0;
    }
    return (int)total;
}

void clip_status_text(char *out, uint32_t max, const char *prefix, uint32_t n)
{
    uint32_t k = 0;
    while (prefix && *prefix && k + 1 < max) out[k++] = *prefix++;
    char tb[12]; int tn = 0; if (n == 0) tb[tn++] = '0'; while (n) { tb[tn++] = (char)('0' + n % 10); n /= 10; }
    while (tn && k + 1 < max) out[k++] = tb[--tn];
    if (k + 3 < max) { out[k++] = ' '; out[k++] = 'B'; }
    out[k] = 0;
}

/* ------------------------------ avisos ------------------------------ */
void clip_toast(const char *msg)
{
    uint32_t k = 0; while (msg && msg[k] && k + 1 < sizeof g_toast) { g_toast[k] = msg[k]; k++; }
    g_toast[k] = 0;
    g_toast_until = timer_get_uptime_ms() + 1800;
}
/* SOMA_609_AVISOS: los que duran 3 s o mas informan de algo: van al historial y, con «no molestar», no se ensenan */
#include "avisos.h"
void clip_toast_ms(const char *msg, uint32_t ms)
{
    if (ms >= 3000 && !avisos_registra(msg, 0)) return;
    clip_toast(msg); g_toast_until = timer_get_uptime_ms() + ms;   /* SOMA_238 */
}
void clip_aviso_urgente(const char *msg, uint32_t ms) { (void)avisos_registra(msg, 1); clip_toast(msg); g_toast_until = timer_get_uptime_ms() + ms; }
/* SOMA_500_OSD: el aviso del volumen y del brillo (teclas del teclado) es una tarjeta con su icono, el numero y una barra que se
 * llena con suavidad; aparece y se desvanece. Antes era un aviso de texto: «Volumen 50 %  [##########----------]». */
#define OSD_MS 1600u
static int g_osd_tipo, g_osd_pct; static int32_t g_osd_vis = -1; static uint64_t g_osd_hasta, g_osd_desde, g_osd_ult;
void clip_osd(int tipo, int pct)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    uint64_t now = timer_get_uptime_ms();
    if (!g_osd_tipo || now >= g_osd_hasta || tipo != g_osd_tipo) { g_osd_desde = now; g_osd_vis = pct * 16; }   /* nueva: sin animar desde otro valor */
    g_osd_tipo = tipo; g_osd_pct = pct; g_osd_hasta = now + OSD_MS;
}
int clip_osd_animando(void) { return g_osd_tipo != 0; }
/* SOMA_951_USO_DIARIO: el que hay a la vista (0 = ninguno), para que el latido recomponga cuando aparece, cambia o se va */
uint32_t clip_toast_firma(void)
{
    if (!g_toast[0] || timer_get_uptime_ms() >= g_toast_until) return 0;
    uint32_t h = 2166136261u; for (const char *p = g_toast; *p; ++p) h = (h ^ (uint8_t)*p) * 16777619u;
    return h ? h : 1u;
}
void clip_toast_quita(void) { g_toast_until = 0; }
int clip_toast_visible(void) { return (g_toast[0] && timer_get_uptime_ms() < g_toast_until) || g_osd_tipo; }   /* SOMA_496_COLA; SOMA_500_OSD */
static void osd_sol(int32_t cx, int32_t cy, uint32_t rgb)
{
    fb_fill_rrect_aa(cx - 6, cy - 6, 12, 12, 6, 0xFF000000u | rgb);
    static const int8_t dx[8] = { 0, 7, 10, 7, 0, -7, -10, -7 }, dy[8] = { -10, -7, 0, 7, 10, 7, 0, -7 };
    for (int k = 0; k < 8; ++k) fb_line_aa((cx + dx[k] * 9 / 10) * 16, (cy + dy[k] * 9 / 10) * 16, (cx + dx[k] * 13 / 10) * 16, (cy + dy[k] * 13 / 10) * 16, 36, 0xFF000000u | rgb);
}
static void osd_dibuja(uint32_t sw, uint32_t sh, uint64_t now)
{
    if (!g_osd_tipo) return;
    int32_t pw = 300, ph = 64, px = ((int32_t)sw - pw) / 2, py = (int32_t)sh - 170;
    if (now >= g_osd_hasta) {                                /* se fue: que se repinte lo de debajo */
        g_osd_tipo = 0; fb_damage(px - 2, py - 2, pw + 4, ph + 4); return;
    }
    uint32_t vivo = (uint32_t)(now - g_osd_desde), queda = (uint32_t)(g_osd_hasta - now);
    uint32_t al = vivo < 120u ? vivo * 255u / 120u : queda < 250u ? queda * 255u / 250u : 255u;   /* aparece y se desvanece */
    int32_t obj = g_osd_pct * 16;                            /* la barra corre hacia el valor nuevo */
    uint32_t dt = (uint32_t)(now - g_osd_ult); g_osd_ult = now; if (dt > 100u) dt = 100u;
    int32_t paso = (obj - g_osd_vis) * (int32_t)dt / 70; if (!paso) paso = obj > g_osd_vis ? 1 : obj < g_osd_vis ? -1 : 0;
    g_osd_vis += paso; if ((paso > 0 && g_osd_vis > obj) || (paso < 0 && g_osd_vis < obj)) g_osd_vis = obj;
    uint32_t a8 = al * 0xF0u / 255u;
    fb_fill_rrect_aa(px, py, pw, ph, 18, (a8 << 24) | 0x0F1624u);
    fb_stroke_rrect_aa(px, py, pw, ph, 18, ((al * 0x70u / 255u) << 24) | 0x64748Bu);
    uint32_t acento = g_osd_tipo == 1 ? 0xFBBF24u : g_osd_pct ? 0x38BDF8u : 0x94A3B8u;
    int32_t ix = px + 34, iy = py + ph / 2;
    if (g_osd_tipo == 1) osd_sol(ix, iy, acento);
    else si_icon(g_osd_pct ? SI_SPEAKER : SI_SPEAKER_OFF, ix, iy, 22, acento);
    const char *nom = g_osd_tipo == 1 ? "Brillo" : g_osd_pct ? "Volumen" : "Silencio";
    si_text(px + 62, py + 8, 22, nom, 14, 0x00E2E8F0u, 1);
    char n[8]; int k = 0, v = g_osd_pct;
    if (v >= 100) { n[k++] = '1'; n[k++] = '0'; n[k++] = '0'; } else { if (v >= 10) n[k++] = (char)('0' + v / 10); n[k++] = (char)('0' + v % 10); }
    n[k++] = ' '; n[k++] = '%'; n[k] = 0;
    si_text(px + pw - 22 - si_text_w(n, 14, 1), py + 8, 22, n, 14, acento, 1);
    int32_t bx = px + 62, bw = pw - 62 - 22, by = py + 38, bh = 8;
    fb_fill_rrect_aa(bx, by, bw, bh, 4, 0xFF1E293Bu);
    int32_t fw = bw * g_osd_vis / 1600;
    if (fw > 0) fb_fill_rrect_aa(bx, by, fw < bh ? bh : fw, bh, 4, 0xFF000000u | acento);
    for (int s = 1; s < 10; ++s) fb_fill_rect(bx + bw * s / 10, by + 2, 1, bh - 4, 0x000F1624);   /* diez tramos */
    fb_damage(px - 2, py - 2, pw + 4, ph + 4);
}

/* ------------------------------ panel de historial ------------------------------ */
int clip_overlay_active(void) { return g_ov_open; }
void clip_overlay_open(void)
{
    g_ov_open = 1; g_ov_sel = 0; g_ov_dirty = 1;
}

static int ov_count(void) { int n = 0; for (int i = 0; i < CLIP_HIST_MAX; i++) if (hist[i].kind != CLIP_NONE) n++; return n; }

/* Sube el elemento idx a la cabecera (para que "Pegar" use ese) */
static void hist_promote(int idx)
{
    if (idx <= 0 || idx >= CLIP_HIST_MAX) return;
    struct clip_ent e = hist[idx];
    for (int i = idx; i > 0; i--) hist[i] = hist[i - 1];
    hist[0] = e; g_seq++;
}

int clip_overlay_key(char c)
{
    int n = ov_count();
    if (c == 27 || c == 25 || c == 'q') { g_ov_open = 0; return 0; }
    if (n == 0) { return 0; }
    if (c == 16 && g_ov_sel > 0) g_ov_sel--;
    else if (c == 14 && g_ov_sel + 1 < n) g_ov_sel++;
    else if (c >= '1' && c <= '8' && (c - '1') < n) { hist_promote(c - '1'); g_ov_open = 0; return 1; }
    else if (c == '\r' || c == '\n') { hist_promote(g_ov_sel); g_ov_open = 0; return 1; }
    else if (c == 4 || c == 127 || c == '\b') { hist_remove(g_ov_sel); g_seq++; if (g_ov_sel >= ov_count() && g_ov_sel > 0) g_ov_sel--; }
    else if (c == 'C') { clip_clear(); g_ov_sel = 0; }
    return 0;
}

static void ov_line(const struct clip_ent *e, char *out, uint32_t max)
{
    uint32_t k = 0;
    if (e->kind == CLIP_IMAGE) {
        const char *p = "Imagen "; while (*p && k + 1 < max) out[k++] = *p++;
        for (int pass = 0; pass < 2; pass++) {
            int v = pass ? e->h : e->w; char tb[12]; int tn = 0; if (!v) tb[tn++] = '0'; while (v) { tb[tn++] = (char)('0' + v % 10); v /= 10; }
            while (tn && k + 1 < max) out[k++] = tb[--tn];
            if (!pass && k + 1 < max) out[k++] = 'x';
        }
    } else {
        if (e->kind == CLIP_FILE) { const char *p = e->cut ? "[cortado] " : "[archivo] "; while (*p && k + 1 < max) out[k++] = *p++; }
        for (uint32_t i = 0; i < e->len && k + 1 < max && k < 60; i++) {
            char ch = e->text[i];
            if (k + 3 >= 60 && ((unsigned char)ch & 0xC0u) == 0xC0u) break;   /* SOMA_951: una letra de varios bytes no se parte */
            if (ch == '\n' || ch == '\r' || ch == '\t') ch = ' ';
            if ((unsigned char)ch < 32) continue;
            out[k++] = ch;
        }
        if (e->len > 60 && k + 4 < max) { out[k++] = '.'; out[k++] = '.'; out[k++] = '.'; }
    }
    out[k] = 0;
}

static int g_clip_tapado;
void clip_tapa(int si) { g_clip_tapado = si; if (si) g_ov_open = 0; }   /* SOMA_954_LLAVE: con la pantalla bloqueada, ni avisos ni portapapeles */
void clip_overlay_draw(void)
{
    uint32_t sw = fb_get_width(), sh = fb_get_height();
    if (sw == 0 || sh == 0) return;
    uint64_t now = timer_get_uptime_ms();
    osd_dibuja(sw, sh, now);                                 /* SOMA_500_OSD */
    if (g_clip_tapado) return;

    if (g_ov_open) {
        int n = ov_count();
        uint32_t pw = 620, row = 36, ph = 76 + (n ? (uint32_t)n * row : 40) + 8;
        if (pw > sw - 20) pw = sw - 20;
        uint32_t px = (sw - pw) / 2, py = sh > ph + 60 ? (sh - ph) / 3 : 10;
        fb_fill_rrect_aa((int32_t)px, (int32_t)py, (int32_t)pw, (int32_t)ph, 16, 0xFF0F1624u);   /* SOMA_951_USO_DIARIO: la letra y las formas del resto */
        fb_stroke_rrect_aa((int32_t)px, (int32_t)py, (int32_t)pw, (int32_t)ph, 16, 0xFF2E4673u);
        si_text((int32_t)px + 18, (int32_t)py + 4, 32, "Portapapeles", 15, 0x00F8FAFCu, 1);
        si_text((int32_t)(px + pw) - 18 - si_text_w("Ctrl+C copiar  \302\267  Ctrl+V pegar", 12, 0), (int32_t)py + 4, 32, "Ctrl+C copiar  \302\267  Ctrl+V pegar", 12, 0x0094A3B8u, 0);
        if (n == 0) {
            si_text((int32_t)px + 20, (int32_t)py + 44, 28, "Vac\303\255o. Copia texto, una imagen o un archivo con Ctrl+C.", 13, 0x0094A3B8u, 0);
        }
        int shown = 0;
        for (int i = 0; i < CLIP_HIST_MAX; i++) {
            if (hist[i].kind == CLIP_NONE) continue;
            uint32_t ry = py + 40 + (uint32_t)shown * row;
            int sel = (shown == g_ov_sel);
            fb_fill_rrect_aa((int32_t)px + 8, (int32_t)ry, (int32_t)pw - 16, (int32_t)row - 4, 8, sel ? 0xFF1D4ED8u : 0xFF162033u);
            char num[4] = { (char)('1' + shown), 0, 0, 0 };
            si_text((int32_t)px + 20, (int32_t)ry, (int32_t)row - 4, num, 13, 0x0038BDF8u, 1);
            uint32_t tx = px + 44;
            if (hist[i].kind == CLIP_IMAGE && hist[i].px) {
                int tw = 40, th = 28;
                fb_blit_scale((int32_t)tx, (int32_t)ry + 1, tw, th, hist[i].px, hist[i].w, hist[i].h, hist[i].w);
                tx += 52;
            }
            char line[80]; ov_line(&hist[i], line, sizeof line);
            si_text_fit((int32_t)tx, (int32_t)ry, (int32_t)row - 4, line, (int32_t)(px + pw - 20 - tx), 13, 0x00E2E8F0u, 0);
            shown++;
        }
        si_text((int32_t)px + 18, (int32_t)(py + ph) - 30, 26, "Intro o 1-8: pegar  \302\267  Supr: borrar  \302\267  C: vaciar  \302\267  Esc: cerrar", 12, 0x0094A3B8u, 0);
        g_ov_dirty = 1;
    } else if (g_ov_dirty) {
        /* el panel acaba de cerrarse: refrescar toda la pantalla para borrarlo */
        g_ov_dirty = 0;
        fb_damage(0, 0, (int32_t)sw, (int32_t)sh);
    }

    if (g_toast[0] && now < g_toast_until) {
        /* SOMA_951_USO_DIARIO: con la letra del sistema (tildes, \303\227, comillas), como el aviso del volumen; y si no cabe, acaba en
         * puntos suspensivos (antes el ancho salia negativo) */
        int32_t tw = si_text_w(g_toast, 14, 0) + 58, th = 42, mx = (int32_t)sw - 40;
        if (tw > mx) tw = mx;
        int32_t tx = ((int32_t)sw - tw) / 2, ty = sh > 120 ? (int32_t)sh - 114 : 10;
        fb_fill_rrect_aa(tx, ty, tw, th, 14, 0xF40F1624u);
        fb_stroke_rrect_aa(tx, ty, tw, th, 14, 0x7064748Bu);
        fb_fill_rrect_aa(tx + 18, ty + th / 2 - 4, 8, 8, 4, 0xFF34D399u);
        si_text_fit(tx + 38, ty, th, g_toast, tw - 54, 14, 0x00E8EEF8u, 0);
        fb_damage(tx - 2, ty - 2, tw + 4, th + 4);
    } else if (g_toast[0]) {
        g_toast[0] = 0;
        g_ov_dirty = 0;
        fb_damage(0, 0, (int32_t)sw, (int32_t)sh);
    }
}
