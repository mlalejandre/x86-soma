/* SOMA_1223_MAC_HFS: ver mac_hfs.h. */
#include "mac_hfs.h"
#define NODO 512u
static uint32_t g16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
static uint32_t g32(const uint8_t *p) { return g16(p) << 16 | g16(p + 2); }
static void p16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void p32(uint8_t *p, uint32_t v) { p16(p, v >> 16); p16(p + 2, v & 0xFFFF); }
static uint32_t sl(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }

/* ---------------------------------------------------------------- los nombres */
static const uint16_t ALTAS[128] = {      /* MacRoman, de 80h en adelante, en Unicode */
    0xC4, 0xC5, 0xC7, 0xC9, 0xD1, 0xD6, 0xDC, 0xE1, 0xE0, 0xE2, 0xE4, 0xE3, 0xE5, 0xE7, 0xE9, 0xE8, 0xEA, 0xEB, 0xED, 0xEC, 0xEE, 0xEF, 0xF1, 0xF3, 0xF2, 0xF4, 0xF6, 0xF5, 0xFA, 0xF9, 0xFB, 0xFC,
    0x2020, 0xB0, 0xA2, 0xA3, 0xA7, 0x2022, 0xB6, 0xDF, 0xAE, 0xA9, 0x2122, 0xB4, 0xA8, 0x2260, 0xC6, 0xD8, 0x221E, 0xB1, 0x2264, 0x2265, 0xA5, 0xB5, 0x2202, 0x2211, 0x220F, 0x3C0, 0x222B, 0xAA, 0xBA, 0x3A9, 0xE6, 0xF8,
    0xBF, 0xA1, 0xAC, 0x221A, 0x192, 0x2248, 0x2206, 0xAB, 0xBB, 0x2026, 0xA0, 0xC0, 0xC3, 0xD5, 0x152, 0x153, 0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0xF7, 0x25CA, 0xFF, 0x178, 0x2044, 0xA4, 0x2039, 0x203A, 0xFB01, 0xFB02,
    0x2021, 0xB7, 0x201A, 0x201E, 0x2030, 0xC2, 0xCA, 0xC1, 0xCB, 0xC8, 0xCD, 0xCE, 0xCF, 0xCC, 0xD3, 0xD4, 0xF8FF, 0xD2, 0xDA, 0xDB, 0xD9, 0x131, 0x2C6, 0x2DC, 0xAF, 0x2D8, 0x2D9, 0x2DA, 0xB8, 0x2DD, 0x2DB, 0x2C7,
};
/* sin acentos: el orden de las letras con acento del Mac es una tabla suya, y con un orden que no fuera el suyo no encontraria el archivo */
static char llana(uint32_t u)
{
    static const char T[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy"; if (u >= 0xC0 && u <= 0xFF) return T[u - 0xC0] == '/' ? '-' : T[u - 0xC0];
    return u == 0x2013 || u == 0x2014 ? '-' : u == 0x2018 || u == 0x2019 || u == 0xB4 ? '\'' : u == 0x201C || u == 0x201D ? '"' : u == 0xAA ? 'a' : u == 0xBA ? 'o' : '_';
}
void mhf_a_mac(const char *s, char *o)
{
    uint32_t n = 0, lar = sl(s), pt = lar; for (uint32_t i = lar; i-- > 1 && lar - i <= 6; ) if (s[i] == '.') { pt = i; break; }      /* si hay que cortar, que no se pierda la terminacion */
    uint32_t cola = lar - pt, letras = 0; for (uint32_t i = 0; i < pt; i++) letras += ((uint8_t)s[i] & 0xC0) != 0x80;
    uint32_t tope = letras + cola > MHF_NOM ? MHF_NOM - cola : MHF_NOM;
    for (uint32_t i = 0; i < lar && n < MHF_NOM; ) {
        if (i < pt && n >= tope) i = pt;
        uint8_t c = (uint8_t)s[i]; uint32_t u, k; if (c < 0x80) { u = c; k = 1; } else if (c < 0xE0) { u = c & 31; k = 2; } else if (c < 0xF0) { u = c & 15; k = 3; } else { u = c & 7; k = 4; }
        for (uint32_t j = 1; j < k; j++) u = u << 6 | ((uint8_t)s[i + j] ? (uint8_t)s[i + j] & 63 : 0); 
        while (k-- && i < lar) i++;
        if (u >= 0x300 && u < 0x370) continue;                  /* acentos sueltos */
        o[n++] = u == ':' ? '-' : u == '`' ? '\'' : u < 32 || u == 127 ? '_' : u < 128 ? (char)u : llana(u);
    }
    o[n] = 0;
}
void mhf_de_mac(const char *s, char *o, uint32_t cap)
{
    uint32_t n = 0; for (; *s; s++) {
        uint8_t c = (uint8_t)*s; uint32_t u = c < 128 ? c : ALTAS[c - 128]; if (u < 32 || u == 127 || u == '/' || u == '\\' || u == ':' || u == '*' || u == '?' || u == '"' || u == '<' || u == '>' || u == '|' || u == 0xF8FF) u = u == '/' ? '-' : '_';
        if (n + 4 >= cap) break;
        if (u < 0x80) o[n++] = (char)u; else if (u < 0x800) { o[n++] = (char)(0xC0 | u >> 6); o[n++] = (char)(0x80 | (u & 63)); } else { o[n++] = (char)(0xE0 | u >> 12); o[n++] = (char)(0x80 | (u >> 6 & 63)); o[n++] = (char)(0x80 | (u & 63)); }
    }
    while (n && (o[n - 1] == '.' || o[n - 1] == ' ')) n--;      /* SOMA no admite que acaben asi */
    if (!n) o[n++] = '_';
    o[n] = 0;
}
#define T4(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))
void mhf_adivina(const char *s, uint32_t *t, uint32_t *c)
{
    static const struct { const char *e; uint32_t t, c; } E[] = {
        { ".txt", T4('T', 'E', 'X', 'T'), T4('t', 't', 'x', 't') }, { ".sit", T4('S', 'I', 'T', '!'), T4('S', 'I', 'T', '!') }, { ".sea", T4('A', 'P', 'P', 'L'), T4('a', 'u', 's', 't') }, { ".hqx", T4('T', 'E', 'X', 'T'), T4('B', 'n', 'H', 'q') }, { ".cpt", T4('P', 'A', 'C', 'T'), T4('C', 'P', 'C', 'T') },
        { ".image", T4('d', 'I', 'm', 'g'), T4('d', 'C', 'p', 'y') }, { ".img", T4('d', 'I', 'm', 'g'), T4('d', 'C', 'p', 'y') }, { ".dsk", T4('d', 'I', 'm', 'g'), T4('d', 'C', 'p', 'y') }, { ".gif", T4('G', 'I', 'F', 'f'), T4('o', 'g', 'l', 'e') }, { ".mod", T4('S', 'T', 'r', 'k'), T4('S', 'N', 'P', 'L') },
        { ".pict", T4('P', 'I', 'C', 'T'), T4('t', 't', 'x', 't') }, { ".mac", T4('P', 'N', 'T', 'G'), T4('M', 'P', 'N', 'T') }, { ".c", T4('T', 'E', 'X', 'T'), T4('t', 't', 'x', 't') }, { ".h", T4('T', 'E', 'X', 'T'), T4('t', 't', 'x', 't') }, { ".md", T4('T', 'E', 'X', 'T'), T4('t', 't', 'x', 't') } };
    uint32_t n = sl(s); *t = *c = T4('?', '?', '?', '?');
    for (uint32_t i = 0; i < sizeof E / sizeof *E; i++) { uint32_t k = sl(E[i].e), j = 0; if (n <= k) continue; while (j < k && ((uint8_t)s[n - k + j] | (s[n - k + j] >= 'A' && s[n - k + j] <= 'Z' ? 32 : 0)) == (uint8_t)E[i].e[j]) j++; if (j == k) { *t = E[i].t; *c = E[i].c; return; } }
}

/* ---------------------------------------------------------------- MacBinary */
static uint32_t crc(const uint8_t *p, uint32_t n) { uint32_t c = 0; while (n--) { c ^= (uint32_t)*p++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000 ? (c << 1 ^ 0x1021) & 0xFFFF : c << 1 & 0xFFFF; } return c; }
int mhf_macbin(const uint8_t *h, uint64_t tam, struct mhf_ent *e)
{
    uint32_t n = h[1], d = g32(h + 83), r = g32(h + 87); if (h[0] || h[74] || h[82] || !n || n > 63 || d > 0x7FFFFF || r > 0x7FFFFF || (!d && !r)) return 0;
    uint64_t q = 128 + (uint64_t)((d + 127) & ~127u) + r; if (tam < q || tam > q + 1024) return 0;
    if (crc(h, 124) != g16(h + 124)) { for (uint32_t i = 101; i < 126; i++) if (h[i]) return 0; for (uint32_t i = 0; i < n; i++) if (h[2 + i] < 32) return 0; }      /* la version 1 no lleva suma */
    if (n > MHF_NOM) n = MHF_NOM;
    for (uint32_t i = 0; i < n; i++) { uint8_t c = h[2 + i]; e->nom[i] = c == ':' ? '-' : c < 128 ? (char)c : llana(ALTAS[c - 128]); }
    e->nom[n] = 0; e->tipo = g32(h + 65); e->creador = g32(h + 69); e->marcas = (uint16_t)((uint32_t)h[73] << 8 & 0xFE00); e->datos = d; e->recursos = r; e->fecha = g32(h + 95); return 1;
}
void mhf_macbin_haz(const struct mhf_ent *e, uint8_t *h)
{
    uint32_t n = sl(e->nom); for (int i = 0; i < 128; i++) h[i] = 0;
    h[1] = (uint8_t)n; for (uint32_t i = 0; i < n; i++) h[2 + i] = (uint8_t)e->nom[i];
    p32(h + 65, e->tipo); p32(h + 69, e->creador); h[73] = (uint8_t)(e->marcas >> 8); p32(h + 83, e->datos); p32(h + 87, e->recursos); p32(h + 91, e->fecha); p32(h + 95, e->fecha); h[101] = (uint8_t)e->marcas; h[122] = h[123] = 129; p16(h + 124, crc(h, 124));
}

/* ---------------------------------------------------------------- hacer un volumen */
struct plan { uint32_t spb, n_bl, mapa, bl0, ext, cat, cat_n; };      /* sectores por bloque; bloques; sectores del mapa; bloques de cada arbol; nodos del catalogo */
static int planea(uint32_t sect, uint32_t n, struct plan *p)
{
    if (sect < 800 || sect > 4194303u) return -1;
    p->spb = 1; while ((sect - 5) / p->spb > 65535 - 16) p->spb++;
    uint32_t q = sect - 2 - 3; p->mapa = q / p->spb / 4096 + 1; p->bl0 = 3 + p->mapa; p->n_bl = (sect - 2 - p->bl0) / p->spb; if (p->n_bl > 65535) p->n_bl = 65535;
    p->ext = sect / 128; if (p->ext < 6) p->ext = 6;
    if (p->ext > 2048) p->ext = 2048;
    p->ext = (p->ext + p->spb - 1) / p->spb;
    uint32_t hojas = n / 2 + 4; p->cat_n = hojas + hojas / 8 + 8;      /* cada archivo, su ficha (unos 130 bytes); cada carpeta, ademas, su hilo: de tres en tres por nodo, y holgado */
    if (p->cat_n < p->ext * p->spb) p->cat_n = p->ext * p->spb;
    if (p->cat_n > 2048) { if (hojas + hojas / 8 + 8 > 2048) return -1; p->cat_n = 2048; }
    p->cat = (p->cat_n + p->spb - 1) / p->spb; p->cat_n = p->cat * p->spb; if (p->cat_n > 2048) p->cat_n = 2048;
    return p->ext + p->cat < p->n_bl ? 0 : -1;
}
uint32_t mhf_meta(uint32_t sect, uint32_t n) { struct plan p; return planea(sect, n, &p) ? 0 : (p.bl0 + (p.ext + p.cat) * p.spb) * 512; }
/* como ordena el Mac los nombres, para las letras que se usan aqui: sin distinguir mayusculas */
static uint32_t alta(uint8_t c) { return c >= 'a' && c <= 'z' ? c - 32u : c; }
static int compara(const char *a, const char *b) { while (*a && alta((uint8_t)*a) == alta((uint8_t)*b)) { a++; b++; } return (int)alta((uint8_t)*a) - (int)alta((uint8_t)*b); }
struct arbol { uint8_t *b; uint32_t max, usados, hoja, primera, ultima, regs, raiz, alto; };
static void nodo_mete(uint8_t *n, const uint8_t *d, uint32_t k) { uint32_t q = g16(n + 10), o = g16(n + 510 - q * 2); for (uint32_t i = 0; i < k; i++) n[o + i] = d[i]; o += k + (k & 1); p16(n + 10, q + 1); p16(n + 510 - (q + 1) * 2, o); }
static uint32_t nodo_cabe(const uint8_t *n) { uint32_t q = g16(n + 10); return 510 - q * 2 - g16(n + 510 - q * 2); }
static uint8_t *nodo_nuevo(struct arbol *t, uint32_t *cual, int tipo, uint32_t alto, uint32_t antes)
{
    if (t->usados >= t->max) return 0;
    uint32_t k = t->usados++; uint8_t *n = t->b + k * NODO; for (uint32_t i = 0; i < NODO; i++) n[i] = 0;
    p32(n + 4, antes); if (antes) p32(t->b + antes * NODO, k);
    n[8] = (uint8_t)tipo; n[9] = (uint8_t)alto; p16(n + 510, 14); *cual = k; return n;
}
static int pon_hoja(struct arbol *t, const uint8_t *d, uint32_t k)
{
    uint8_t *n = t->hoja ? t->b + t->hoja * NODO : 0; if (!n || nodo_cabe(n) < k + (k & 1) + 2) { uint32_t c; n = nodo_nuevo(t, &c, 0xFF, 1, t->hoja); if (!n) return -1; if (!t->primera) t->primera = c; t->hoja = t->ultima = c; }
    nodo_mete(n, d, k); t->regs++; return 0;
}
static int pon_indices(struct arbol *t, uint32_t clave)          /* encima de las hojas, los nodos que dicen por cual ir. clave: lo que mide en ellos */
{
    if (!t->primera) return 0;
    uint32_t a = t->primera, alto = 1;
    while (g32(t->b + a * NODO)) {
        uint32_t antes = 0, pri = 0; alto++;
        for (uint32_t h = a; h; h = g32(t->b + h * NODO)) {
            uint8_t r[48]; const uint8_t *q = t->b + h * NODO + 14; for (uint32_t i = 0; i < clave + 1; i++) r[i] = i <= q[0] ? q[i] : 0;
            r[0] = (uint8_t)clave; uint32_t k = (clave + 2) & ~1u; p32(r + k, h); k += 4;
            uint8_t *n = antes ? t->b + antes * NODO : 0; if (!n || nodo_cabe(n) < k + 2) { uint32_t c; n = nodo_nuevo(t, &c, 0, alto, antes); if (!n) return -1; if (!pri) pri = c; antes = c; }
            nodo_mete(n, r, k);
        }
        a = pri;
    }
    t->raiz = a; t->alto = alto; return 0;
}
static void pon_cabeza(struct arbol *t, uint32_t clave)
{
    uint8_t *n = t->b; n[8] = 1; p16(n + 10, 3); p16(n + 14, t->alto); p32(n + 16, t->raiz); p32(n + 20, t->regs); p32(n + 24, t->primera); p32(n + 28, t->ultima); p16(n + 32, NODO); p16(n + 34, clave); p32(n + 36, t->max); p32(n + 40, t->max - t->usados);
    for (uint32_t i = 0; i < t->usados; i++) n[248 + i / 8] |= (uint8_t)(0x80 >> (i & 7));
    p16(n + 510, 14); p16(n + 508, 120); p16(n + 506, 248); p16(n + 504, 504);
}
static uint32_t clave(uint8_t *r, uint32_t padre, const char *nom) { uint32_t n = sl(nom), k = 7 + n; for (uint32_t i = 0; i < 40; i++) r[i] = 0; r[0] = (uint8_t)(6 + n); p32(r + 2, padre); r[6] = (uint8_t)n; for (uint32_t i = 0; i < n; i++) r[7 + i] = (uint8_t)nom[i]; return (k + 1) & ~1u; }
static uint32_t hilo(uint8_t *r, uint32_t de, uint32_t padre, const char *nom, int tipo) { uint32_t k = clave(r, de, ""); for (uint32_t i = 0; i < 46; i++) r[k + i] = 0; r[k] = (uint8_t)tipo; p32(r + k + 10, padre); uint32_t n = sl(nom); r[k + 14] = (uint8_t)n; for (uint32_t i = 0; i < n; i++) r[k + 15 + i] = (uint8_t)nom[i]; return k + 46; }
int mhf_haz(struct mhf_vol *v, const char *nombre, uint32_t fecha)
{
    struct plan p; if (planea(v->sect, v->n, &p)) return -1;
    uint8_t *m = v->meta; v->meta_n = (p.bl0 + (p.ext + p.cat) * p.spb) * 512; for (uint32_t i = 0; i < v->meta_n; i++) m[i] = 0;
    v->bloque = p.spb * 512; v->n_bl = p.n_bl; v->bl0 = p.bl0; uint32_t b = p.ext + p.cat, raiz_f = 0, raiz_d = 0, nf = 0, nd = 0;
    /* a cada uno, su numero (la raiz es el 2; los demas, desde el 16) y sus bloques */
    for (uint32_t i = 0; i < v->n; i++) {
        struct mhf_ent *e = &v->e[i]; e->id = 16 + i; if (e->padre > v->n || (e->padre && !v->e[e->padre - 1].dir)) return -1;
        if (e->dir) { nd++; raiz_d += !e->padre; continue; }
        nf++; raiz_f += !e->padre; uint32_t a = (e->datos + v->bloque - 1) / v->bloque, r = (e->recursos + v->bloque - 1) / v->bloque; if (a > v->n_bl || r > v->n_bl || b + a + r > v->n_bl) return -1;
        e->b_d = a ? b : 0; b += a; e->b_r = r ? b : 0; b += r;
    }
    struct arbol x = { m + p.bl0 * 512, p.ext * p.spb > 2048 ? 2048 : p.ext * p.spb, 1, 0, 0, 0, 0, 0, 0 }, c = { m + (p.bl0 + p.ext * p.spb) * 512, p.cat_n, 1, 0, 0, 0, 0, 0, 0 };
    pon_cabeza(&x, 7);
    /* el catalogo va ordenado por carpeta y nombre: por seleccion entre los de cada carpeta */
    uint8_t r[128]; uint32_t k = clave(r, 1, nombre), vr = raiz_f + raiz_d; for (uint32_t i = 0; i < 70; i++) r[k + i] = 0;
    r[k] = 1; p16(r + k + 4, vr); p32(r + k + 6, 2); p32(r + k + 10, fecha); p32(r + k + 14, fecha); if (pon_hoja(&c, r, k + 70)) return -1;
    for (uint32_t d = 0; d <= v->n; d++) {
        if (d && !v->e[d - 1].dir) continue;
        uint32_t id = d ? v->e[d - 1].id : 2; k = hilo(r, id, d ? (v->e[d - 1].padre ? v->e[v->e[d - 1].padre - 1].id : 2) : 1, d ? v->e[d - 1].nom : nombre, 3); if (pon_hoja(&c, r, k)) return -1;
        const struct mhf_ent *ant = 0;
        for (;;) {
            const struct mhf_ent *s = 0; for (uint32_t i = 0; i < v->n; i++) { const struct mhf_ent *e = &v->e[i]; if (e->padre != d || (ant && compara(e->nom, ant->nom) <= 0) || (s && compara(e->nom, s->nom) >= 0)) continue; s = e; }
            if (!s) break;
            ant = s; uint8_t g[160]; for (uint32_t i = 0; i < 160; i++) g[i] = 0;
            k = clave(g, id, s->nom); uint8_t *q = g + k;
            if (s->dir) { uint32_t h = 0; for (uint32_t i = 0; i < v->n; i++) h += v->e[i].padre == (uint32_t)(s - v->e) + 1; q[0] = 1; p16(q + 4, h); p32(q + 6, s->id); p32(q + 10, s->fecha); p32(q + 14, s->fecha); if (pon_hoja(&c, g, k + 70)) return -1; continue; }
            uint32_t a = (s->datos + v->bloque - 1) / v->bloque, z = (s->recursos + v->bloque - 1) / v->bloque;
            q[0] = 2; p32(q + 4, s->tipo); p32(q + 8, s->creador); p16(q + 12, s->marcas); p32(q + 20, s->id); p16(q + 24, s->b_d); p32(q + 26, s->datos); p32(q + 30, a * v->bloque); p16(q + 34, s->b_r); p32(q + 36, s->recursos); p32(q + 40, z * v->bloque); p32(q + 44, s->fecha); p32(q + 48, s->fecha);
            p16(q + 74, s->b_d); p16(q + 76, a); p16(q + 86, s->b_r); p16(q + 88, z); if (pon_hoja(&c, g, k + 102)) return -1;
        }
    }
    if (pon_indices(&c, 37)) return -1;
    pon_cabeza(&c, 37);
    /* el mapa de bloques y la cabecera, con su copia */
    for (uint32_t i = 0; i < b; i++) m[3 * 512 + i / 8] |= (uint8_t)(0x80 >> (i & 7));
    uint8_t *h = m + 1024; uint32_t nn = sl(nombre); if (nn > 27) nn = 27;
    p16(h, 0x4244); p32(h + 2, fecha); p32(h + 6, fecha); p16(h + 10, 0x0100); p16(h + 12, raiz_f); p16(h + 14, 3); p16(h + 16, b); p16(h + 18, p.n_bl); p32(h + 20, v->bloque); p32(h + 24, v->bloque * 4); p16(h + 28, p.bl0); p32(h + 30, 16 + v->n); p16(h + 34, p.n_bl - b);
    h[36] = (uint8_t)nn; for (uint32_t i = 0; i < nn; i++) h[37 + i] = (uint8_t)nombre[i];
    p32(h + 74, p.ext * v->bloque); p32(h + 78, p.cat * v->bloque); p16(h + 82, raiz_d); p32(h + 84, nf); p32(h + 88, nd); p32(h + 130, p.ext * v->bloque); p16(h + 134, 0); p16(h + 136, p.ext); p32(h + 146, p.cat * v->bloque); p16(h + 150, p.ext); p16(h + 152, p.cat);
    v->mdb2 = h; return 0;
}
static int limpio(struct mhf_vol *v, uint32_t s, uint32_t max, uint8_t *b)     /* un sector como se hizo, o varios seguidos del mismo archivo (hasta max). Devuelve cuantos; -1, mal */
{
    if (s * 512 < v->meta_n && s < v->meta_n / 512) { for (uint32_t i = 0; i < 512; i++) b[i] = v->meta[s * 512 + i]; return 1; }
    for (uint32_t i = 0; i < 512; i++) b[i] = 0;
    if (s == v->sect - 2) { for (uint32_t i = 0; i < 162; i++) b[i] = v->mdb2[i]; return 1; }
    if (s < v->bl0) return 1;
    uint32_t bl = (s - v->bl0) / (v->bloque / 512), en = (s - v->bl0) % (v->bloque / 512) * 512;
    static uint32_t ult; for (uint32_t j = 0; j < v->n; j++) {     /* de quien es: casi siempre del mismo que el anterior */
        uint32_t i = (ult + j) % v->n; const struct mhf_ent *e = &v->e[i]; if (e->dir) continue;
        for (int r = 0; r < 2; r++) { uint32_t p = r ? e->b_r : e->b_d, t = r ? e->recursos : e->datos; if (!t || bl < p || bl - p >= (t + v->bloque - 1) / v->bloque) continue; ult = i; uint32_t o = (bl - p) * v->bloque + en; if (o >= t) return 1; uint32_t c = t - o, k = c / 512 < max ? c / 512 : max; if (k > 1) return v->lee(v->ctx, e, r, o, b, k * 512) ? -1 : (int)k; return v->lee(v->ctx, e, r, o, b, c < 512 ? c : 512) ? -1 : 1; }
    }
    return 1;
}
int mhf_lee(struct mhf_vol *v, uint32_t s, uint32_t n, uint8_t *b)
{
    while (n) {
        if (s >= v->sect) return -1;
        const uint8_t *t = v->tr && s / 8 < v->n_tr ? v->tr[s / 8] : 0; int k = 1; if (t) for (uint32_t i = 0; i < 512; i++) b[i] = t[(s & 7) * 512 + i];
        else { uint32_t m = 1; while (m < n && !(v->tr && (s + m) / 8 < v->n_tr && v->tr[(s + m) / 8])) m++; if ((k = limpio(v, s, m, b)) < 1) return -1; }
        n -= (uint32_t)k; s += (uint32_t)k; b += (uint32_t)k * 512;
    }
    return 0;
}
int mhf_escribe(struct mhf_vol *v, uint32_t s, uint32_t n, const uint8_t *b, void *(*pide)(uint32_t))
{
    for (; n; n--, s++, b += 512) {
        if (s >= v->sect || !v->tr || s / 8 >= v->n_tr) return -1;
        uint8_t *t = v->tr[s / 8]; if (!t) { t = (uint8_t *)pide(4096); if (!t) return -1; for (uint32_t i = 0; i < 8; i++) if ((s & ~7u) + i < v->sect && limpio(v, (s & ~7u) + i, 1, t + i * 512) < 1) return -1; v->tr[s / 8] = t; }
        for (uint32_t i = 0; i < 512; i++) t[(s & 7) * 512 + i] = b[i];
    }
    return 0;
}

/* ---------------------------------------------------------------- leer un volumen */
static int64_t donde(const struct mhf_lector *l, const uint32_t *x, uint32_t bl) { for (int i = 0; i < 6; i += 2) { if (bl < x[i + 1]) return x[i] + bl; bl -= x[i + 1]; } (void)l; return -1; }
static int nodo(struct mhf_lector *l, const uint32_t *x, uint32_t n, uint8_t *b)      /* el nodo n de un arbol */
{
    uint32_t spb = l->bloque / 512; int64_t q = donde(l, x, n / spb); if (q < 0 || q >= l->n_bl) return -1; return l->sector(l->ctx, l->bl0 + (uint32_t)q * spb + n % spb, b);
}
int mhf_abre(struct mhf_lector *l)
{
    uint8_t b[512]; if (l->sector(l->ctx, 2, b) || g16(b) != 0x4244) return -1;
    l->n_bl = g16(b + 18); l->bloque = g32(b + 20); l->bl0 = g16(b + 28); if (!l->bloque || (l->bloque & 511) || !l->n_bl) return -1;
    for (int i = 0; i < 6; i++) { l->exv[i] = g16(b + 134 + i * 2); l->cat[i] = g16(b + 150 + i * 2); }
    uint32_t n = b[36] > 27 ? 27 : b[36]; for (uint32_t i = 0; i < n; i++) l->nombre[i] = (char)b[37 + i];
    l->nombre[n] = 0; if (nodo(l, l->exv, 0, b) || b[8] != 1) return -1;
    l->ext_hojas = g32(b + 24); if (nodo(l, l->cat, 0, b) || b[8] != 1) return -1;
    l->raiz_hojas = g32(b + 24); return 0;
}
int mhf_recorre(struct mhf_lector *l, int (*cada)(void *, const struct mhf_ent *), void *x)
{
    uint8_t b[512]; int hay = 0; uint32_t vueltas = 0;
    for (uint32_t h = l->raiz_hojas; h; h = g32(b)) {
        if (++vueltas > 65536 || nodo(l, l->cat, h, b) || b[8] != 0xFF) return -1;
        uint32_t n = g16(b + 10); if (n > 40) return -1;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t o = g16(b + 510 - i * 2), f = g16(b + 508 - i * 2); if (o < 14 || f > 512 || f < o + 8 || !b[o]) continue;
            uint32_t k = (o + b[o] + 2) & ~1u, nl = b[o + 6]; if (k + 2 > f || nl > 31 || nl + 6u > b[o]) continue;
            const uint8_t *q = b + k; struct mhf_ent e; for (uint32_t j = 0; j < sizeof e; j++) ((uint8_t *)&e)[j] = 0;
            if (q[0] != 1 && q[0] != 2) continue;
            if (k + (q[0] == 1 ? 70u : 102u) > f) continue;
            for (uint32_t j = 0; j < nl; j++) e.nom[j] = (char)b[o + 7 + j];
            e.padre = g32(b + o + 2); e.dir = q[0] == 1; e.origen = h << 6 | i;
            if (e.dir) { e.id = g32(q + 6); e.fecha = g32(q + 14); if (e.id == 2) continue; }
            else { e.id = g32(q + 20); e.tipo = g32(q + 4); e.creador = g32(q + 8); e.marcas = (uint16_t)g16(q + 12); e.datos = g32(q + 26); e.recursos = g32(q + 36); e.fecha = g32(q + 48); for (int j = 0; j < 6; j++) { e.ext[0][j] = g16(q + 74 + j * 2); e.ext[1][j] = g16(q + 86 + j * 2); } }
            hay++; if (cada && cada(x, &e)) return hay;
        }
    }
    return hay;
}
static int64_t bloque_de(struct mhf_lector *l, const struct mhf_ent *e, int rec, uint32_t bl)      /* el bloque bl de una parte; si esta muy partida, el resto de los trozos, en su arbol */
{
    int64_t q = donde(l, e->ext[rec], bl); if (q >= 0) return q;
    uint8_t b[512]; uint32_t v = 0; for (uint32_t h = l->ext_hojas; h; h = g32(b)) {
        if (++v > 65536 || nodo(l, l->exv, h, b) || b[8] != 0xFF) return -1;
        uint32_t n = g16(b + 10); if (n > 40) return -1;
        for (uint32_t i = 0; i < n; i++) { uint32_t o = g16(b + 510 - i * 2); if (o < 14 || o + 20 > 512 || b[o] != 7 || b[o + 1] != (rec ? 0xFF : 0) || g32(b + o + 2) != e->id) continue; uint32_t p = g16(b + o + 6), x[6]; for (int j = 0; j < 6; j++) x[j] = g16(b + o + 8 + (uint32_t)j * 2); if (bl >= p && (q = donde(l, x, bl - p)) >= 0) return q; }
    }
    return -1;
}
int mhf_saca(struct mhf_lector *l, const struct mhf_ent *e, int rec, uint32_t off, uint8_t *b, uint32_t n)
{
    uint8_t s[512]; uint32_t t = rec ? e->recursos : e->datos; if (off > t || n > t - off) return -1;
    while (n) {
        int64_t q = bloque_de(l, e, rec, off / l->bloque); if (q < 0 || q >= l->n_bl) return -1;
        if (l->sector(l->ctx, l->bl0 + (uint32_t)q * (l->bloque / 512) + off % l->bloque / 512, s)) return -1;
        uint32_t o = off & 511, k = 512 - o < n ? 512 - o : n; for (uint32_t i = 0; i < k; i++) *b++ = s[o + i];
        off += k; n -= k;
    }
    return 0;
}
