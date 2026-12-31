/* SOMA_1325_FOTOS (incluido en web_page.c): una foto cuyo tamano en pantalla no se sabe todavia no se descodifica al llegar. Se lee lo que mide en su cabecera, se
 * maqueta con eso y se guarda como ha venido; luego se descodifica al tamano al que se ve, y solo si esta cerca de la pantalla. Antes se descodificaba entera para saber lo que media y se
 * encogia despues: la portada de Filmaffinity eran 185 carteles y 540 MB de puntos para verlos a la cuarta parte. */
#include "web_gira.h"
#define FOTO_MIN 16384u                                                  /* puntos: las mas pequenas, al llegar */
static uint32_t be16f(const uint8_t *d) { return (uint32_t)d[0] << 8 | d[1]; }
static uint32_t le16f(const uint8_t *d) { return (uint32_t)d[1] << 8 | d[0]; }
/* lo que dice la cabecera; 0 = no se sabe */
static int foto_mide(const uint8_t *d, uint32_t n, int *w, int *h)
{
    uint32_t a = 0, b = 0;
    if (n >= 33 && !memcmp(d, "\x89PNG\r\n\x1a\n", 8) && !memcmp(d + 12, "IHDR", 4)) { a = be16f(d + 16) << 16 | be16f(d + 18); b = be16f(d + 20) << 16 | be16f(d + 22); }
    else if (n >= 30 && !memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WEBP", 4)) {
        if (!memcmp(d + 12, "VP8X", 4)) { a = 1 + (le16f(d + 24) | (uint32_t)d[26] << 16); b = 1 + (le16f(d + 27) | (uint32_t)d[29] << 16); }
        else if (!memcmp(d + 12, "VP8L", 4) && d[20] == 0x2F) { uint32_t v = le16f(d + 21) | le16f(d + 23) << 16; a = (v & 0x3FFF) + 1; b = (v >> 14 & 0x3FFF) + 1; }
        else if (!memcmp(d + 12, "VP8 ", 4) && d[23] == 0x9D && d[24] == 0x01 && d[25] == 0x2A) { a = le16f(d + 26) & 0x3FFF; b = le16f(d + 28) & 0x3FFF; }
    } else if (n >= 4 && d[0] == 0xFF && d[1] == 0xD8) {
        for (uint32_t i = 2; i + 9 < n;) {
            if (d[i] != 0xFF) return 0;
            const uint8_t m = d[i + 1]; if (m == 0xFF) { i++; continue; }
            if (m == 0x01 || (m >= 0xD0 && m <= 0xD8)) { i += 2; continue; }
            if (m == 0xDA || m == 0xD9) return 0;
            if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) { b = be16f(d + i + 5); a = be16f(d + i + 7); if (wi_jpeg_gira(d, n) >= 5) { const uint32_t t = a; a = b; b = t; } break; }
            const uint32_t l = be16f(d + i + 2); if (l < 2) return 0;
            i += 2 + l;
        }
    }
    else if (n > 8 && wi_is_svg(d, n)) return wi_svg_mide(d, n, w, h);      /* SOMA_1342: los escudos y logotipos en SVG se dibujaban a su medida (1200x1200) para verlos a 30 puntos */
    if (!a || !b || a > 32768 || b > 32768) return 0;
    *w = (int)a; *h = (int)b; return 1;
}
static int foto_lim(const struct wpage *p) { return p->vh > 0 ? p->vh + p->vh / 2 : 900; }      /* la distancia a la que se piden */
static void foto_suelta(struct wpage *p, struct wp_img *e) { if (!e->crudo) return; p->crudas_b -= e->crudo_n; p->crudas--; kfree(e->crudo); e->crudo = 0; e->crudo_n = 0; }
/* 1 = medida y guardada: se descodificara cuando haga falta */
static int foto_espera(struct wpage *p, struct wp_img *e, const uint8_t *d, uint32_t n)
{
    int w, h; if (n < 1024 || e->painted || e->crudo || fmt180_off() || p->crudas_b + n > WP_IMG_BUDGET / 4u) return 0;
    const int sin = e->size_dep || e->js_want, lejos = !sin && p->lay && e->dw > 0 && e->dh > 0 && e->dist > foto_lim(p);      /* de lo que no es un <img> puesto en la pagina no se sabe donde esta: como siempre */
    if ((!sin && !lejos) || !foto_mide(d, n, &w, &h) || (uint32_t)w * (uint32_t)h < FOTO_MIN || wi_anim_frames(d, n) > 1) return 0;
    uint8_t *q = (uint8_t *)kmalloc(n); if (!q) return 0;
    memcpy(q, d, n); e->crudo = q; e->crudo_n = n; p->crudas++; p->crudas_b += n;
    if (wi_is_svg(d, n)) { e->is_svg = 1; e->ratio_only = (uint8_t)svg_ratio_only((const char *)d, n); }
    e->w = w; e->h = h; e->has_alpha = 1; e->state = 2; e->aplazada = 0; p->img_ok++; p->img_scan_key = 0;
    return 1;
}
static void img_decode_ya(struct wpage *p, struct wp_img *e, const uint8_t *data, uint32_t len);
static void img_decode_into(struct wpage *p, struct wp_img *e, const uint8_t *data, uint32_t len)
{
    if (!e->sacando && !e->px && !s_ya && foto_espera(p, e, data, len)) return;
    const struct wp_img a = *e; if (e->sacando && p->img_ok > 0) p->img_ok--;
    e->px = 0; e->sacando = 0; e->ya = 0; img_decode_ya(p, e, data, len);
    if (a.px && e->px) { const uint32_t by = (uint32_t)a.pw * (uint32_t)a.ph * 4u; p->img_bytes = p->img_bytes > by ? p->img_bytes - by : 0; kfree(a.px); }      /* se habia pedido otra vez porque ahora se ve mas grande */
    else if (a.px) { const int fallo = e->state; *e = a; e->state = 2; e->redraws = 9; if (fallo == 1 && p->img_pending > 0) p->img_pending--; p->img_ok++; }
}
/* al momento: guardar la imagen, copiarla */
static void foto_ya(struct wpage *p, struct wp_img *e)
{
    if (!e->crudo) return;
    uint8_t *d = e->crudo; const uint32_t n = e->crudo_n; e->crudo = 0; e->crudo_n = 0; p->crudas--; p->crudas_b -= n; e->sacando = 1; img_decode_into(p, e, d, n); kfree(d);
}
