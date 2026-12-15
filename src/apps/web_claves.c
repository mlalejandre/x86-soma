/* SOMA_824_CLAVES: ver web_claves.h */
#include "web_claves.h"
#include <stddef.h>

void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);

static int sigual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void copia(char *d, const char *s, uint32_t cap)
{
    uint32_t i = 0;
    for (; s && s[i] && i + 1 < cap; i++) { char c = s[i]; d[i] = (c == '\t' || c == '\n' || c == '\r') ? ' ' : c; }
    d[i] = 0;
}
int wc_busca(const struct wc *c, const char *o, const char *u) { for (int i = 0; c && i < c->n; i++) if (!c->e[i].nunca && sigual(c->e[i].origen, o) && sigual(c->e[i].usuario, u ? u : "")) return i; return -1; }
int wc_primera(const struct wc *c, const char *o) { for (int i = 0; c && i < c->n; i++) if (!c->e[i].nunca && sigual(c->e[i].origen, o)) return i; return -1; }
int wc_nunca(const struct wc *c, const char *o) { for (int i = 0; c && i < c->n; i++) if (c->e[i].nunca && sigual(c->e[i].origen, o)) return 1; return 0; }
int wc_que_ofrecer(const struct wc *c, const char *o, const char *u, const char *k)
{
    if (!o || !o[0] || !k || !k[0] || wc_nunca(c, o)) return 0;
    int i = wc_busca(c, o, u);
    if (i < 0) return 1;
    return sigual(c->e[i].clave, k) ? 0 : 2;
}
int wc_guarda_cuenta(struct wc *c, const char *o, const char *u, const char *k)
{
    if (!c || !o || !o[0] || !k || !k[0]) return 0;
    int i = wc_busca(c, o, u);
    if (i < 0) { if (c->n >= WC_MAX) return 0; i = c->n++; memset(&c->e[i], 0, sizeof c->e[i]); copia(c->e[i].origen, o, WC_LEN); copia(c->e[i].usuario, u ? u : "", WC_LEN); }
    copia(c->e[i].clave, k, WC_LEN); c->gen++;
    return 1;
}
int wc_pon_nunca(struct wc *c, const char *o)
{
    if (!c || !o || !o[0] || wc_nunca(c, o) || c->n >= WC_MAX) return 0;
    struct wc_ent *e = &c->e[c->n++]; memset(e, 0, sizeof *e); copia(e->origen, o, WC_LEN); e->nunca = 1; c->gen++;
    return 1;
}
int wc_quita_i(struct wc *c, int i)
{
    if (!c || i < 0 || i >= c->n) return 0;
    memset(&c->e[i], 0, sizeof c->e[i]);                           /* sin restos de la contrasena en la memoria */
    memmove(&c->e[i], &c->e[i + 1], (size_t)(c->n - i - 1) * sizeof c->e[0]); c->n--;
    memset(&c->e[c->n], 0, sizeof c->e[0]); c->gen++;
    return 1;
}
static uint32_t pon(char *o, uint32_t p, uint32_t cap, const char *s) { while (s && *s && p + 1 < cap) o[p++] = *s++; return p; }
uint32_t wc_texto(const struct wc *c, char *o, uint32_t cap)
{
    uint32_t p = 0; if (!cap) return 0;
    for (int i = 0; i < c->n && p + 3 * WC_LEN + 8 < cap; i++) {
        p = pon(o, p, cap, c->e[i].origen); p = pon(o, p, cap, "\t"); p = pon(o, p, cap, c->e[i].usuario); p = pon(o, p, cap, "\t");
        p = pon(o, p, cap, c->e[i].clave); p = pon(o, p, cap, c->e[i].nunca ? "\t1\n" : "\t0\n");
    }
    o[p] = 0; return p;
}
void wc_carga(struct wc *c, const char *s, uint32_t n)
{
    memset(c, 0, sizeof *c);
    for (uint32_t i = 0; i < n && c->n < WC_MAX; ) {
        uint32_t e = i; while (e < n && s[e] != '\n') e++;
        const char *f[4]; uint32_t fl[4]; int k = 0; uint32_t a = i;
        for (uint32_t j = i; j <= e && k < 4; j++) if (j == e || s[j] == '\t') { f[k] = s + a; fl[k] = j - a; k++; a = j + 1; }
        if (k == 4 && fl[0] > 0 && fl[0] < WC_LEN && fl[1] < WC_LEN && fl[2] < WC_LEN) {
            struct wc_ent *x = &c->e[c->n];
            for (uint32_t q = 0; q < fl[0]; q++) x->origen[q] = f[0][q];
            for (uint32_t q = 0; q < fl[1]; q++) x->usuario[q] = f[1][q];
            for (uint32_t q = 0; q < fl[2]; q++) x->clave[q] = f[2][q];
            x->nunca = fl[3] && f[3][0] == '1';
            if (x->nunca || x->clave[0]) c->n++; else memset(x, 0, sizeof *x);
        }
        i = e + 1;
    }
    c->gen++;
}
static uint32_t pon_html(char *o, uint32_t p, uint32_t cap, const char *s)
{
    for (; *s && p + 8 < cap; s++) {
        if (*s == '<') p = pon(o, p, cap, "&lt;"); else if (*s == '>') p = pon(o, p, cap, "&gt;");
        else if (*s == '&') p = pon(o, p, cap, "&amp;"); else if (*s == '"') p = pon(o, p, cap, "&quot;"); else o[p++] = *s;
    }
    return p;
}
uint32_t wc_pagina(const struct wc *c, int claro, int cifrado, const char *base, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap < 64) return 0;
    p = pon(o, p, cap, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>Contrase\303\261as</title><style>");
    p = pon(o, p, cap, claro ? "body{background:#f6f7fb;color:#1b2436}.k{color:#6b778c}.f{background:#fff;border:1px solid #dde3ee}"
                             : "body{background:#0f1420;color:#e6ebf5}.k{color:#8995ab}.f{background:#161d2b;border:1px solid #263247}");
    p = pon(o, p, cap, "body{font:15px sans-serif;margin:0}.c{max-width:820px;margin:0 auto;padding:36px 24px}h1{font-size:26px;font-weight:600;margin:0 0 6px}"
                       ".s{font-size:13px;margin-bottom:22px}.f{border-radius:12px;padding:6px 0;margin-bottom:22px}h2{font-size:14px;font-weight:600;margin:0;padding:10px 18px 6px}"
                       ".e{display:flex;padding:8px 18px;align-items:baseline}.e .o{flex:1}.e .u{flex:1}.q{color:#d14343;font-size:12px;margin-left:14px}</style></head><body><div class=\"c\"><h1>Contrase\303\261as</h1><p class=\"s k\">");
    p = pon(o, p, cap, cifrado ? "Se guardan cifradas con la contrase\303\261a de la sesi\303\263n. Los agentes de SOMA no pueden leerlas."
                               : "Sin contrase\303\261a de sesi\303\263n se guardan sin cifrar (los agentes de SOMA no pueden leerlas). Ponla en Ajustes &gt; Privacidad para cifrarlas.");
    p = pon(o, p, cap, "</p>");
    char nb[12];
    for (int pasada = 0; pasada < 2; pasada++) {
        int hay = 0;
        for (int i = 0; i < c->n && p + 900 < cap; i++) {
            if ((pasada == 0) == (c->e[i].nunca != 0)) continue;
            if (!hay) { p = pon(o, p, cap, pasada ? "<div class=\"f\"><h2>Nunca se guardan</h2>" : "<div class=\"f\"><h2>Guardadas</h2>"); hay = 1; }
            p = pon(o, p, cap, "<div class=\"e\"><span class=\"o\">"); p = pon_html(o, p, cap, c->e[i].origen); p = pon(o, p, cap, "</span>");
            if (!pasada) { p = pon(o, p, cap, "<span class=\"u k\">"); p = pon_html(o, p, cap, c->e[i].usuario[0] ? c->e[i].usuario : "(sin usuario)"); p = pon(o, p, cap, " \302\267 \342\200\242\342\200\242\342\200\242\342\200\242\342\200\242\342\200\242</span>"); }
            p = pon(o, p, cap, "<a class=\"q\" href=\""); p = pon(o, p, cap, base); p = pon(o, p, cap, "?quitar=");
            int k = 0, v = i; char r[12]; do { r[k++] = (char)('0' + v % 10); v /= 10; } while (v); int j = 0; while (k) nb[j++] = r[--k]; nb[j] = 0;
            p = pon(o, p, cap, nb); p = pon(o, p, cap, "\">Quitar</a></div>");
        }
        if (hay) p = pon(o, p, cap, "</div>");
    }
    if (!c->n) p = pon(o, p, cap, "<p class=\"k\">Todav\303\255a no hay contrase\303\261as guardadas. Al entrar en un sitio, el navegador ofrece guardarla.</p>");
    p = pon(o, p, cap, "</div></body></html>");
    o[p] = 0; return p;
}
