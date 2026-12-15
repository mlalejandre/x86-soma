/* SOMA_821_MARCADORES: ver web_marc.h */
#include "web_marc.h"
#include <stddef.h>

void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int sigual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void copia(char *d, const char *s, uint32_t cap)
{
    uint32_t i = 0;
    for (; s && s[i] && i + 1 < cap; i++) { char c = s[i]; d[i] = (c == '\t' || c == '\n' || c == '\r') ? ' ' : c; }
    if (s && s[i]) while (i > 0 && ((unsigned char)d[i - 1] & 0xC0) == 0x80) i--;   /* cortado: sin medio caracter */
    if (s && s[i] && i > 0 && ((unsigned char)d[i - 1] & 0xC0) == 0xC0) i--;
    d[i] = 0;
}
int wm_busca(const struct wm *m, const char *url) { for (int i = 0; m && url && i < m->n; i++) if (sigual(m->e[i].url, url)) return i; return -1; }
int wm_pon(struct wm *m, const char *url, const char *tit)
{
    if (!m || !url || !url[0] || sl(url) >= WH_URL || m->n >= WM_MAX || wm_busca(m, url) >= 0) return 0;
    struct wm_ent *e = &m->e[m->n++]; memset(e, 0, sizeof *e);
    copia(e->url, url, sizeof e->url); copia(e->tit, tit && tit[0] ? tit : url, sizeof e->tit);
    m->gen++; return 1;
}
int wm_quita_i(struct wm *m, int i)
{
    if (!m || i < 0 || i >= m->n) return 0;
    memmove(&m->e[i], &m->e[i + 1], (size_t)(m->n - i - 1) * sizeof m->e[0]); m->n--; m->gen++; return 1;
}
int wm_quita(struct wm *m, const char *url) { return wm_quita_i(m, wm_busca(m, url)); }
int wm_mueve(struct wm *m, int de, int a)
{
    if (!m || de < 0 || de >= m->n || a < 0 || a >= m->n || de == a) return 0;
    struct wm_ent t = m->e[de];
    if (de < a) memmove(&m->e[de], &m->e[de + 1], (size_t)(a - de) * sizeof t); else memmove(&m->e[a + 1], &m->e[a], (size_t)(de - a) * sizeof t);
    m->e[a] = t; m->gen++; return 1;
}
int wm_renombra(struct wm *m, int i, const char *tit)
{
    if (!m || i < 0 || i >= m->n || !tit || !tit[0]) return 0;
    copia(m->e[i].tit, tit, sizeof m->e[i].tit); m->gen++; return 1;
}
static uint32_t pon(char *o, uint32_t p, uint32_t cap, const char *s) { while (s && *s && p + 1 < cap) o[p++] = *s++; return p; }
uint32_t wm_guarda(const struct wm *m, char *o, uint32_t cap)
{
    uint32_t p = 0; if (!cap) return 0;
    for (int i = 0; i < m->n; i++) {
        if (p + sl(m->e[i].url) + sl(m->e[i].tit) + 4 >= cap) break;
        p = pon(o, p, cap, m->e[i].url); p = pon(o, p, cap, "\t"); p = pon(o, p, cap, m->e[i].tit); p = pon(o, p, cap, "\n");
    }
    o[p] = 0; return p;
}
void wm_carga(struct wm *m, const char *s, uint32_t n)
{
    m->n = 0; m->gen++;
    for (uint32_t i = 0; i < n; ) {
        uint32_t e = i; while (e < n && s[e] != '\n') e++;
        uint32_t t = i; while (t < e && s[t] != '\t') t++;
        char url[WH_URL], tit[WH_TIT]; uint32_t ul = t - i;
        if (t < e && ul > 0 && ul < sizeof url) {
            for (uint32_t k = 0; k < ul; k++) url[k] = s[i + k];
            url[ul] = 0;
            uint32_t tl = e - t - 1; if (tl >= sizeof tit) tl = sizeof tit - 1;
            for (uint32_t k = 0; k < tl; k++) tit[k] = s[t + 1 + k];
            tit[tl] = 0;
            (void)wm_pon(m, url, tit);
        }
        i = e + 1;
    }
}
int wm_sugiere(const struct wm *m, const char *q, int *idx, int max)
{
    int sc[WM_MAX < 16 ? WM_MAX : 16], n = 0;
    if (!m || !q || max <= 0) return 0;
    if (max > 16) max = 16;
    for (int i = 0; i < m->n; i++) {
        int s = wh_casa(m->e[i].url, m->e[i].tit, q); if (s < 0) continue;
        int k;
        if (n < max) k = n++;
        else { if (s <= sc[max - 1]) continue; k = max - 1; }
        while (k > 0 && sc[k - 1] < s) { sc[k] = sc[k - 1]; idx[k] = idx[k - 1]; k--; }
        sc[k] = s; idx[k] = i;
    }
    return n;
}
void wm_etiqueta(const struct wm_ent *e, char *o, uint32_t cap, int max)
{
    const char *t = e->tit[0] ? e->tit : e->url; uint32_t p = 0; int cars = 0, corta = 0;
    int sitio = !e->tit[0] || sigual(e->tit, e->url);
    if (sitio) {                                                   /* sin titulo: el sitio */
        t = e->url;
        if (t[0] == 'h' && t[1] == 't' && t[2] == 't' && t[3] == 'p') { while (*t && *t != ':') t++; while (*t == ':' || *t == '/') t++; }
        if (t[0] == 'w' && t[1] == 'w' && t[2] == 'w' && t[3] == '.') t += 4;
    }
    for (uint32_t i = 0; t[i]; i++) {
        unsigned char c = (unsigned char)t[i];
        if ((c & 0xC0) != 0x80) { if (cars >= max) { corta = 1; break; } cars++; }
        if (sitio && c == '/' && cars > 1) { corta = 0; break; }   /* el sitio, sin la ruta */
        if (p + 5 >= cap) { corta = 1; break; }
        o[p++] = (char)c;
    }
    while (p > 0 && o[p - 1] == ' ') p--;
    if (corta && p + 4 < cap) { o[p++] = (char)0xE2; o[p++] = (char)0x80; o[p++] = (char)0xA6; }
    o[p] = 0;
}
static uint32_t pon_html(char *o, uint32_t p, uint32_t cap, const char *s)
{
    for (; *s && p + 8 < cap; s++) {
        if (*s == '<') p = pon(o, p, cap, "&lt;"); else if (*s == '>') p = pon(o, p, cap, "&gt;");
        else if (*s == '&') p = pon(o, p, cap, "&amp;"); else if (*s == '"') p = pon(o, p, cap, "&quot;"); else o[p++] = *s;
    }
    return p;
}
uint32_t wm_pagina(const struct wm *m, int claro, const char *base, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap < 64) return 0;
    p = pon(o, p, cap, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>Marcadores</title><style>");
    p = pon(o, p, cap, claro ? "body{background:#f6f7fb;color:#1b2436}a{color:#1b2436}.k{color:#6b778c}.f{background:#fff;border:1px solid #dde3ee}"
                             : "body{background:#0f1420;color:#e6ebf5}a{color:#e6ebf5}.k{color:#8995ab}.f{background:#161d2b;border:1px solid #263247}");
    p = pon(o, p, cap, "body{font:15px sans-serif;margin:0}.c{max-width:820px;margin:0 auto;padding:36px 24px}h1{font-size:26px;font-weight:600;margin:0 0 6px}"
                       ".s{font-size:13px;margin-bottom:22px}.f{border-radius:12px;padding:6px 0}.e{display:flex;padding:8px 18px;align-items:baseline}"
                       ".e a.t{text-decoration:none;flex:1;overflow:hidden;white-space:nowrap;text-overflow:ellipsis}.k{font-size:12px;margin-left:10px;white-space:nowrap}"
                       ".q{color:#d14343;font-size:12px;margin-left:14px}</style></head><body><div class=\"c\"><h1>Marcadores</h1><p class=\"s k\">");
    if (!m->n) p = pon(o, p, cap, "Todav\303\255a no hay marcadores. Pulsa Ctrl+D o la estrella de la barra para guardar una p\303\241gina.</p>");
    else {
        char nb[16]; int k = 0, v = m->n; char r[16]; do { r[k++] = (char)('0' + v % 10); v /= 10; } while (v); int j = 0; while (k) nb[j++] = r[--k]; nb[j] = 0;
        p = pon(o, p, cap, nb); p = pon(o, p, cap, m->n == 1 ? " marcador" : " marcadores"); p = pon(o, p, cap, "</p><div class=\"f\">");
        for (int i = 0; i < m->n && p + 1600 < cap; i++) {
            p = pon(o, p, cap, "<div class=\"e\"><a class=\"t\" href=\""); p = pon_html(o, p, cap, m->e[i].url); p = pon(o, p, cap, "\">");
            p = pon_html(o, p, cap, m->e[i].tit[0] ? m->e[i].tit : m->e[i].url); p = pon(o, p, cap, "</a><span class=\"k\">");
            char et[80]; struct wm_ent sin = m->e[i]; sin.tit[0] = 0; wm_etiqueta(&sin, et, sizeof et, 40); p = pon_html(o, p, cap, et);
            p = pon(o, p, cap, "</span><a class=\"q\" href=\""); p = pon(o, p, cap, base); p = pon(o, p, cap, "?quitar=");
            k = 0; v = i; do { r[k++] = (char)('0' + v % 10); v /= 10; } while (v); j = 0; while (k) nb[j++] = r[--k]; nb[j] = 0; p = pon(o, p, cap, nb);
            p = pon(o, p, cap, "\">Quitar</a></div>");
        }
        p = pon(o, p, cap, "</div>");
    }
    p = pon(o, p, cap, "</div></body></html>");
    o[p] = 0; return p;
}
