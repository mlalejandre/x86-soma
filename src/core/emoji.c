/* SOMA_620_EMOJI: ver emoji.h */
#include "emoji.h"
#include "../fonts/emoji_datos.inc"
#if !defined(SOMA_HOST_TEST)
#include "fb.h"
#include "mem.h"
#endif

volatile int emoji_selector_pedido;

static int busca(uint32_t cp)
{
    static int16_t idx[0x800];                       /* indice por los 11 bits bajos (con sondeo lineal); se llena la primera vez */
    static int listo;
    if (!listo) {
        for (int i = 0; i < 0x800; i++) idx[i] = -1;
        for (int i = 0; i < EMOJI_N; i++) { uint32_t h = (EMOJI_TAB[i].cp * 2654435761u) >> 21; while (idx[h & 0x7FF] >= 0) h++; idx[h & 0x7FF] = (int16_t)i; }
        listo = 1;
    }
    uint32_t h = (cp * 2654435761u) >> 21;
    for (int k = 0; k < 0x800; k++, h++) { int i = idx[h & 0x7FF]; if (i < 0) return -1; if (EMOJI_TAB[i].cp == cp) return i; }
    return -1;
}
int emoji_tiene(uint32_t cp) { return cp >= 0xA9 && busca(cp) >= 0; }
int emoji_n(void) { return EMOJI_N; }
uint32_t emoji_cp(int i) { return i >= 0 && i < EMOJI_N ? EMOJI_TAB[i].cp : 0; }
int emoji_cat(int i) { return i >= 0 && i < EMOJI_N ? EMOJI_TAB[i].cat : -1; }
int emoji_ncat(void) { return EMOJI_NCAT; }
const char *emoji_nombre_cat(int c) { return c >= 0 && c < EMOJI_NCAT ? EMOJI_CAT[c] : ""; }

int emoji_decodifica(uint32_t cp, uint32_t out[32 * 32])
{
    int i = busca(cp); if (i < 0) return -1;
    uint32_t p = EMOJI_TAB[i].off, fin = (i + 1 < EMOJI_N && EMOJI_TAB[i + 1].off > p) ? EMOJI_TAB[i + 1].off : (uint32_t)sizeof EMOJI_DATOS;
    int n = 0;
    while (n < 1024 && p < fin) {
        uint8_t c = EMOJI_DATOS[p++];
        if (c < 128) {
            if (p + 4 > fin) return -1;
            uint32_t v = (uint32_t)EMOJI_DATOS[p + 3] << 24 | (uint32_t)EMOJI_DATOS[p] << 16 | (uint32_t)EMOJI_DATOS[p + 1] << 8 | EMOJI_DATOS[p + 2]; p += 4;
            for (int k = 0; k <= c && n < 1024; k++) out[n++] = v;
        } else {
            for (int k = 0; k < c - 127 && n < 1024; k++) {
                if (p + 4 > fin) return -1;
                out[n++] = (uint32_t)EMOJI_DATOS[p + 3] << 24 | (uint32_t)EMOJI_DATOS[p] << 16 | (uint32_t)EMOJI_DATOS[p + 1] << 8 | EMOJI_DATOS[p + 2]; p += 4;
            }
        }
    }
    return n == 1024 ? 0 : -1;
}
/* cada pixel de salida = media (ponderada por alfa) de la zona de entrada que cubre; al ampliar, el pixel mas cercano suavizado */
void emoji_escala(const uint32_t in[32 * 32], uint32_t *out, int t)
{
    if (t <= 0) return;
    for (int y = 0; y < t; y++) for (int x = 0; x < t; x++) {
        int x0 = x * 32 / t, x1 = ((x + 1) * 32 + t - 1) / t, y0 = y * 32 / t, y1 = ((y + 1) * 32 + t - 1) / t;
        if (x1 <= x0) x1 = x0 + 1;
        if (y1 <= y0) y1 = y0 + 1;
        uint32_t sa = 0, sr = 0, sg = 0, sb = 0, n = 0;
        for (int j = y0; j < y1 && j < 32; j++) for (int i = x0; i < x1 && i < 32; i++) {
            uint32_t p = in[j * 32 + i], a = p >> 24;
            sa += a; sr += ((p >> 16) & 255) * a; sg += ((p >> 8) & 255) * a; sb += (p & 255) * a; n++;
        }
        if (!sa) { out[y * t + x] = 0; continue; }
        out[y * t + x] = (sa / n) << 24 | (sr / sa) << 16 | (sg / sa) << 8 | (sb / sa);
    }
}
int emoji_utf8(uint32_t cp, char o[5])
{
    int n;
    if (cp < 0x80) { o[0] = (char)cp; n = 1; }
    else if (cp < 0x800) { o[0] = (char)(0xC0 | cp >> 6); o[1] = (char)(0x80 | (cp & 63)); n = 2; }
    else if (cp < 0x10000) { o[0] = (char)(0xE0 | cp >> 12); o[1] = (char)(0x80 | ((cp >> 6) & 63)); o[2] = (char)(0x80 | (cp & 63)); n = 3; }
    else { o[0] = (char)(0xF0 | cp >> 18); o[1] = (char)(0x80 | ((cp >> 12) & 63)); o[2] = (char)(0x80 | ((cp >> 6) & 63)); o[3] = (char)(0x80 | (cp & 63)); n = 4; }
    o[n] = 0;
    return n;
}

#if !defined(SOMA_HOST_TEST)
/* pequena cache de imagenes ya escaladas (el texto repite los mismos emoji a los mismos tamanos) */
#define EC_N 48
#define EC_MAX 96
static struct { uint32_t cp; int t; uint32_t *px; uint32_t uso; } ec[EC_N];
static uint32_t ec_reloj;
void emoji_dibuja(int32_t x, int32_t y, int t, uint32_t cp, uint32_t alfa)
{
    if (t < 4) return;
    if (t > EC_MAX) t = EC_MAX;
    int k = -1, viejo = 0;
    for (int i = 0; i < EC_N; i++) {
        if (ec[i].px && ec[i].cp == cp && ec[i].t == t) { k = i; break; }
        if (!ec[i].px || ec[i].uso < ec[viejo].uso || (ec[viejo].px && !ec[i].px)) viejo = i;
    }
    if (k < 0) {
        static uint32_t img[1024];
        if (emoji_decodifica(cp, img)) return;
        if (ec[viejo].px && ec[viejo].t != t) { kfree(ec[viejo].px); ec[viejo].px = 0; }
        if (!ec[viejo].px) ec[viejo].px = (uint32_t *)kmalloc((size_t)EC_MAX * EC_MAX * 4u);
        if (!ec[viejo].px) return;
        emoji_escala(img, ec[viejo].px, t);
        ec[viejo].cp = cp; ec[viejo].t = t; k = viejo;
    }
    ec[k].uso = ++ec_reloj;
    if (alfa >= 255) { fb_blit_alpha(x, y, ec[k].px, t, t, t); return; }
    static uint32_t tmp[EC_MAX * EC_MAX];
    for (int i = 0; i < t * t; i++) { uint32_t p = ec[k].px[i]; tmp[i] = (((p >> 24) * alfa / 255) << 24) | (p & 0xFFFFFFu); }
    fb_blit_alpha(x, y, tmp, t, t, t);
}
#endif
