/* SOMA_820_HISTORIAL: ver web_hist.h */
#include "web_hist.h"
#include <stddef.h>

void *memmove(void *d, const void *s, size_t n);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int sigual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int empieza(const char *s, const char *p) { while (*p) { if (*s++ != *p++) return 0; } return 1; }
static int minus(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static void copia(char *d, const char *s, uint32_t cap)
{
    uint32_t i = 0;
    for (; s && s[i] && i + 1 < cap; i++) { char c = s[i]; d[i] = (c == '\t' || c == '\n' || c == '\r') ? ' ' : c; }
    while (i > 0 && ((unsigned char)d[i - 1] & 0xC0) == 0x80 && i + 1 >= cap) i--;   /* no cortar un caracter a medias */
    if (i > 0 && i + 1 >= cap && ((unsigned char)d[i - 1] & 0xC0) == 0xC0) i--;
    d[i] = 0;
}
int wh_apuntable(const char *u)
{
    if (!u || !u[0] || sl(u) >= WH_URL) return 0;
    if (empieza(u, "about:") || empieza(u, "data:") || empieza(u, "javascript:") || empieza(u, "blob:")) return 0;
    if (empieza(u, "file:///sys/")) return 0;                           /* la pagina de inicio, la del historial... */
    return empieza(u, "http://") || empieza(u, "https://") || empieza(u, "file:///");
}
static int busca(const struct wh *h, const char *u) { for (int i = 0; i < h->n; i++) if (sigual(h->e[i].url, u)) return i; return -1; }
int wh_add(struct wh *h, const char *url, const char *tit, int64_t t)
{
    if (!h || !wh_apuntable(url)) return 0;
    int i = busca(h, url); struct wh_ent e;
    if (i >= 0) { e = h->e[i]; memmove(&h->e[1], &h->e[0], (size_t)i * sizeof e); e.n++; }
    else {
        memset(&e, 0, sizeof e); copia(e.url, url, sizeof e.url); e.n = 1;
        int m = h->n < WH_MAX ? h->n : WH_MAX - 1;
        memmove(&h->e[1], &h->e[0], (size_t)m * sizeof e);
        if (h->n < WH_MAX) h->n++;
    }
    if (tit && tit[0]) copia(e.tit, tit, sizeof e.tit);
    if (t > 0) e.t = t;
    h->e[0] = e; h->gen++;
    return 1;
}
int wh_titulo(struct wh *h, const char *url, const char *tit)
{
    if (!h || !url || !tit || !tit[0]) return 0;
    int i = busca(h, url); if (i < 0) return 0;
    char t[WH_TIT]; copia(t, tit, sizeof t);
    if (sigual(t, h->e[i].tit)) return 0;
    memcpy(h->e[i].tit, t, sizeof t); h->gen++; return 1;
}
void wh_borra(struct wh *h) { if (h) { h->n = 0; h->gen++; } }
int wh_quita(struct wh *h, const char *url)
{
    int i = h ? busca(h, url) : -1; if (i < 0) return 0;
    memmove(&h->e[i], &h->e[i + 1], (size_t)(h->n - i - 1) * sizeof h->e[0]); h->n--; h->gen++; return 1;
}

/* ------------------------------------------------------------ archivo */
static uint32_t pon(char *o, uint32_t p, uint32_t cap, const char *s) { while (*s && p + 1 < cap) o[p++] = *s++; return p; }
static uint32_t pon_num(char *o, uint32_t p, uint32_t cap, int64_t v)
{
    char b[24]; int k = 0; int neg = v < 0; uint64_t u = neg ? (uint64_t)(-v) : (uint64_t)v;
    do { b[k++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (neg && p + 1 < cap) o[p++] = '-';
    while (k && p + 1 < cap) o[p++] = b[--k];
    return p;
}
uint32_t wh_guarda(const struct wh *h, char *o, uint32_t cap)
{
    uint32_t p = 0; if (!cap) return 0;
    for (int i = h->n - 1; i >= 0; i--) {                              /* de la mas antigua a la ultima: al cargar quedan en orden */
        const struct wh_ent *e = &h->e[i];
        if (p + sl(e->url) + sl(e->tit) + 40 >= cap) break;
        p = pon_num(o, p, cap, e->t); p = pon(o, p, cap, "\t"); p = pon_num(o, p, cap, e->n); p = pon(o, p, cap, "\t");
        p = pon(o, p, cap, e->url); p = pon(o, p, cap, "\t"); p = pon(o, p, cap, e->tit); p = pon(o, p, cap, "\n");
    }
    o[p] = 0; return p;
}
void wh_carga(struct wh *h, const char *s, uint32_t n)
{
    h->n = 0; h->gen++;
    uint32_t i = 0;
    while (i < n) {
        uint32_t e = i; while (e < n && s[e] != '\n') e++;
        /* t \t n \t url \t titulo */
        int64_t t = 0; uint32_t k = i, veces = 0; int neg = 0;
        if (k < e && s[k] == '-') { neg = 1; k++; }
        while (k < e && s[k] >= '0' && s[k] <= '9') t = t * 10 + (s[k++] - '0');
        if (neg) t = -t;
        if (k < e && s[k] == '\t') {
            k++; while (k < e && s[k] >= '0' && s[k] <= '9') veces = veces * 10 + (uint32_t)(s[k++] - '0');
            if (k < e && s[k] == '\t') {
                k++; uint32_t u0 = k; while (k < e && s[k] != '\t') k++;
                char url[WH_URL], tit[WH_TIT]; uint32_t ul = k - u0, tl = 0;
                if (ul > 0 && ul < sizeof url) {
                    memcpy(url, s + u0, ul); url[ul] = 0;
                    if (k < e) { k++; tl = e - k; if (tl >= sizeof tit) tl = sizeof tit - 1; memcpy(tit, s + k, tl); }
                    tit[tl] = 0;
                    if (wh_add(h, url, tit, t)) h->e[0].n = veces ? veces : 1;
                }
            }
        }
        i = e + 1;
    }
}

/* ------------------------------------------------------------ sugerencias */
static const char *sin_esquema(const char *u)
{
    if (empieza(u, "https://")) u += 8; else if (empieza(u, "http://")) u += 7; else if (empieza(u, "file://")) u += 7;
    if (empieza(u, "www.")) u += 4;
    return u;
}
static int contiene(const char *s, const char *p, uint32_t pn)   /* sin distinguir mayusculas (ASCII); 1 = en cualquier sitio, 2 = al principio de una palabra */
{
    int r = 0;
    for (uint32_t i = 0; s[i]; i++) {
        uint32_t k = 0; while (k < pn && s[i + k] && minus((unsigned char)s[i + k]) == minus((unsigned char)p[k])) k++;
        if (k == pn) {
            unsigned char a = i ? (unsigned char)s[i - 1] : ' ';
            int borde = !((a >= 'a' && a <= 'z') || (a >= 'A' && a <= 'Z') || (a >= '0' && a <= '9') || a >= 0x80);
            if (borde) return 2;
            r = 1;
        }
    }
    return r;
}
int wh_casa(const char *url, const char *tit, const char *q)
{
    const char *u = sin_esquema(url); int sc = 0;
    while (*q == ' ') q++;
    uint32_t qn = sl(q); while (qn && q[qn - 1] == ' ') qn--;
    if (!qn) return -1;
    uint32_t k = 0; while (k < qn && u[k] && minus((unsigned char)u[k]) == minus((unsigned char)q[k])) k++;
    if (k == qn) sc += 1000;                                       /* la direccion empieza por lo escrito */
    for (uint32_t i = 0; i < qn; ) {                               /* cada palabra, en la direccion o en el titulo */
        while (i < qn && q[i] == ' ') i++;
        uint32_t j = i; while (j < qn && q[j] != ' ') j++;
        if (j == i) break;
        int a = contiene(u, q + i, j - i), b = contiene(tit, q + i, j - i);
        if (!a && !b) return -1;
        sc += (a == 2 || b == 2) ? 120 : 40;
        i = j;
    }
    return sc;
}
static int puntua(const struct wh_ent *e, int pos, const char *q)
{
    int sc = wh_casa(e->url, e->tit, q);
    if (sc < 0) return -1;
    sc += (int)(e->n > 20 ? 20 : e->n) * 15;                       /* las mas visitadas */
    sc += (WH_MAX - pos) / 3;                                      /* y las recientes */
    return sc;
}
int wh_sugiere(const struct wh *h, const char *q, int *idx, int max)
{
    int sc[WH_SUG]; int n = 0;
    if (!h || !q || max <= 0) return 0;
    if (max > WH_SUG) max = WH_SUG;
    for (int i = 0; i < h->n; i++) {
        int s = puntua(&h->e[i], i, q); if (s < 0) continue;
        int k;
        if (n < max) k = n++;
        else { if (s <= sc[max - 1]) continue; k = max - 1; }
        while (k > 0 && sc[k - 1] < s) { sc[k] = sc[k - 1]; idx[k] = idx[k - 1]; k--; }
        sc[k] = s; idx[k] = i;
    }
    return n;
}
int wh_completa(const struct wh *h, const char *q, char *o, uint32_t cap)
{
    uint32_t qn = sl(q);
    if (!h || qn < 2 || !cap) return 0;
    for (uint32_t i = 0; i < qn; i++) if (q[i] == ' ') return 0;     /* con blancos es una busqueda */
    int best = -1; uint32_t bv = 0;
    for (int i = 0; i < h->n; i++) {
        const char *u = sin_esquema(h->e[i].url); uint32_t k = 0;
        while (k < qn && u[k] && minus((unsigned char)u[k]) == minus((unsigned char)q[k])) k++;
        if (k == qn && u[qn] && (best < 0 || h->e[i].n > bv)) { best = i; bv = h->e[i].n; }
    }
    if (best < 0) return 0;
    /* se completa hasta el final del nombre del sitio (y su barra), como Chrome: "wik" -> "wikipedia.org/" */
    const char *u = sin_esquema(h->e[best].url); uint32_t e = 0;
    while (u[e] && u[e] != '/') e++;
    if (u[e] == '/') e++;
    if (e <= qn) { e = sl(u); }                                    /* lo escrito ya pasa del sitio: la direccion entera */
    if (e >= cap) return 0;
    memcpy(o, q, qn); memcpy(o + qn, u + qn, e - qn); o[e] = 0;    /* lo escrito tal cual (mayusculas) y el resto */
    return 1;
}

/* ------------------------------------------------------------ pagina */
static uint32_t pon_html(char *o, uint32_t p, uint32_t cap, const char *s)
{
    for (; *s && p + 8 < cap; s++) {
        if (*s == '<') p = pon(o, p, cap, "&lt;"); else if (*s == '>') p = pon(o, p, cap, "&gt;");
        else if (*s == '&') p = pon(o, p, cap, "&amp;"); else if (*s == '"') p = pon(o, p, cap, "&quot;"); else o[p++] = *s;
    }
    return p;
}
static void fecha(int64_t dias, int *a, int *m, int *d)                 /* dias desde 1970 -> fecha civil (Howard Hinnant) */
{
    int64_t z = dias + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
    int64_t doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int64_t dd = doy - (153 * mp + 2) / 5 + 1, mm = mp < 10 ? mp + 3 : mp - 9;
    *a = (int)(y + (mm <= 2)); *m = (int)mm; *d = (int)dd;
}
static int64_t dia_local(int64_t t, int (*desfase)(int64_t), int *hh, int *mi)
{
    int64_t l = t + (desfase ? (int64_t)desfase(t / 60) * 60 : 0);
    int64_t d = l >= 0 ? l / 86400 : (l - 86399) / 86400, s = l - d * 86400;
    if (hh) *hh = (int)(s / 3600);
    if (mi) *mi = (int)(s / 60 % 60);
    return d;
}
uint32_t wh_pagina(const struct wh *h, int64_t ahora, int (*desfase)(int64_t), int claro, char *o, uint32_t cap)
{
    static const char *MES[12] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };
    uint32_t p = 0; if (cap < 64) return 0;
    p = pon(o, p, cap, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>Historial</title><style>");
    p = pon(o, p, cap, claro ? "body{background:#f6f7fb;color:#1b2436}a{color:#1b2436}.h,.k{color:#6b778c}.f{background:#fff;border:1px solid #dde3ee}"
                             : "body{background:#0f1420;color:#e6ebf5}a{color:#e6ebf5}.h,.k{color:#8995ab}.f{background:#161d2b;border:1px solid #263247}");
    p = pon(o, p, cap, "body{font:15px sans-serif;margin:0}.c{max-width:820px;margin:0 auto;padding:36px 24px}h1{font-size:26px;font-weight:600;margin:0 0 6px}"
                       ".s{font-size:13px;margin-bottom:22px}.f{border-radius:12px;padding:6px 0;margin:0 0 22px}h2{font-size:14px;font-weight:600;margin:0;padding:10px 18px 6px}"
                       ".e{display:flex;padding:7px 18px;align-items:baseline}.h{width:56px;font-size:13px;flex:none}.e a{text-decoration:none;flex:1;overflow:hidden;white-space:nowrap;text-overflow:ellipsis}"
                       ".k{font-size:12px;margin-left:10px;white-space:nowrap}.b{color:#d14343}</style></head><body><div class=\"c\"><h1>Historial</h1><p class=\"s k\">");
    if (!h->n) p = pon(o, p, cap, "Todav\303\255a no has visitado ninguna p\303\241gina.");
    else {
        p = pon_num(o, p, cap, h->n); p = pon(o, p, cap, h->n == 1 ? " p\303\241gina" : " p\303\241ginas");
        p = pon(o, p, cap, " \302\267 <a class=\"b\" href=\"file:///sys/historial_web.html?borrar\">Borrar el historial</a>");
    }
    p = pon(o, p, cap, "</p>");
    int64_t hoy = dia_local(ahora, desfase, 0, 0), dia_ant = -(1LL << 40); int abierto = 0;
    for (int i = 0; i < h->n && p + 1200 < cap; i++) {
        const struct wh_ent *e = &h->e[i]; int hh = 0, mi = 0;
        int64_t d = e->t > 0 ? dia_local(e->t, desfase, &hh, &mi) : -(1LL << 39);
        if (d != dia_ant) {
            if (abierto) p = pon(o, p, cap, "</div>");
            p = pon(o, p, cap, "<div class=\"f\"><h2>");
            if (e->t <= 0) p = pon(o, p, cap, "Sin fecha");
            else if (d == hoy) p = pon(o, p, cap, "Hoy");
            else if (d == hoy - 1) p = pon(o, p, cap, "Ayer");
            else { int a, m, dd; fecha(d, &a, &m, &dd); p = pon_num(o, p, cap, dd); p = pon(o, p, cap, " de "); p = pon(o, p, cap, MES[(m - 1) % 12]); p = pon(o, p, cap, " de "); p = pon_num(o, p, cap, a); }
            p = pon(o, p, cap, "</h2>"); abierto = 1; dia_ant = d;
        }
        p = pon(o, p, cap, "<div class=\"e\"><span class=\"h\">");
        if (e->t > 0) { if (hh < 10) p = pon(o, p, cap, "0"); p = pon_num(o, p, cap, hh); p = pon(o, p, cap, ":"); if (mi < 10) p = pon(o, p, cap, "0"); p = pon_num(o, p, cap, mi); }
        p = pon(o, p, cap, "</span><a href=\""); p = pon_html(o, p, cap, e->url); p = pon(o, p, cap, "\">");
        p = pon_html(o, p, cap, e->tit[0] ? e->tit : e->url);
        p = pon(o, p, cap, "</a><span class=\"k\">");
        { const char *u = sin_esquema(e->url); char sitio[80]; uint32_t k = 0; while (u[k] && u[k] != '/' && k + 1 < sizeof sitio) { sitio[k] = u[k]; k++; } sitio[k] = 0; p = pon_html(o, p, cap, sitio); }
        p = pon(o, p, cap, "</span></div>");
    }
    if (abierto) p = pon(o, p, cap, "</div>");
    p = pon(o, p, cap, "</div></body></html>");
    o[p] = 0; return p;
}
